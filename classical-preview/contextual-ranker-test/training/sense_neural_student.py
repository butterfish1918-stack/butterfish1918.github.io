"""v92: learn compact contextual character representations from training-only BERT residuals."""
import argparse
import collections
import hashlib
import json
import random
from pathlib import Path
import numpy as np
import torch
from torch import nn
from torch.nn.utils.rnn import pack_padded_sequence,pad_packed_sequence
from sense_encoder import MODEL,REVISION,prepare,encode
from sense_learn import read_groups,split_rows
from sense_contextual import centered_vectors
from sense_discriminative import vector

DIM=64

def input_rows(rows,ids):
    out=[]
    for r in rows:
        p=prepare(r["word"],r["text"])
        if p is None:raise ValueError("Invalid selected occurrence")
        text,start,end=p
        if not 0<=start<end<=len(text)<=160:raise ValueError("Invalid context span")
        out.append(([ids.get(c,1) for c in text],[0]*start+[1]*(end-start)+[2]*(len(text)-end)))
    return out

def batch_inputs(samples,indices,rng=None):
    lengths=[len(samples[i][0]) for i in indices]
    x=torch.zeros((len(indices),max(lengths)),dtype=torch.long)
    regions=torch.zeros_like(x)
    for j,i in enumerate(indices):
        chars,marks=samples[i]
        if rng is not None:chars=[1 if rng.random()<.03 else c for c in chars]
        x[j,:len(chars)]=torch.tensor(chars)
        regions[j,:len(chars)]=torch.tensor(marks)
    return x,regions,lengths

class ContextStudent(nn.Module):
    def __init__(self,size,initial=None,dim=DIM):
        super().__init__()
        self.embedding=nn.Embedding(size,64,padding_idx=0)
        if initial is not None:
            with torch.no_grad():self.embedding.weight.copy_(torch.as_tensor(initial))
        self.region=nn.Embedding(3,8)
        self.rnn=nn.LSTM(72,64,batch_first=True,bidirectional=True)
        self.dropout=nn.Dropout(.15)
        self.out=nn.Linear(128,dim)
    def forward(self,x,regions,lengths):
        v=torch.cat([self.embedding(x),self.region(regions)],dim=-1)
        packed=pack_padded_sequence(self.dropout(v),lengths,batch_first=True,enforce_sorted=False)
        h,_=self.rnn(packed)
        h,_=pad_packed_sequence(h,batch_first=True,total_length=x.shape[1])
        mask=(regions==1).unsqueeze(-1)
        pooled=(h*mask).sum(1)/mask.sum(1).clamp(min=1)
        return self.out(self.dropout(pooled))

def teacher_targets(rows,vectors,dim=DIM):
    from sklearn.decomposition import PCA
    grouped=collections.defaultdict(list)
    for i,x in vectors.items():grouped[rows[i]["word"]].append(x)
    means={word:np.mean(xs,axis=0,dtype=np.float64) for word,xs in grouped.items()}
    keys=sorted(vectors)
    residual=np.stack([vectors[i]-means[rows[i]["word"]] for i in keys])
    if len(keys)<dim:raise ValueError("Insufficient teacher representations")
    projected=PCA(n_components=dim,svd_solver="randomized",random_state=0).fit_transform(residual)
    projected/=np.maximum(projected.std(axis=0),1e-6)
    return {i:x.astype(np.float32) for i,x in zip(keys,projected)}

def predict(net,samples):
    net.eval();out={}
    with torch.inference_mode():
        for start in range(0,len(samples),128):
            ids=list(range(start,min(start+128,len(samples))))
            values=net(*batch_inputs(samples,ids)).numpy()
            if not np.isfinite(values).all():raise ValueError("Nonfinite student representation")
            out.update(zip(ids,values))
    return out

def classify(train,dev,tv,dv,dim):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    for i,r in enumerate(train):by[r["word"]].append(i)
    for i,r in enumerate(dev):ev[r["word"]].append(i)
    stats={k:{"correct":0,"covered":0,"rareCorrect":0,"rareN":0} for k in ("lexical","neural-only","hybrid")}
    for word,examples in ev.items():
        ids=by.get(word,[]);labels=[train[i]["gold"] for i in ids];counts=collections.Counter(labels)
        if len(counts)>1:
            a,b=centered_vectors(ids,examples,tv,dv,np,dim)
            v=DictVectorizer(sparse=True)
            x=v.fit_transform([vector(word,train[i]["text"]) for i in ids])
            z=v.transform([vector(word,dev[i]["text"]) for i in examples])
            aa,bb=csr_matrix(a*16.),csr_matrix(b*16.)
            matrices={"lexical":(x,z),"neural-only":(aa,bb),"hybrid":(hstack([x,aa],format="csr"),hstack([z,bb],format="csr"))}
        for name,out in stats.items():
            predictions=[None]*len(examples)
            if len(counts)==1:predictions=[labels[0]]*len(examples)
            elif len(counts)>1:
                xx,zz=matrices[name]
                clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0).fit(xx,labels)
                predictions=clf.predict(zz)
            for i,p in zip(examples,predictions):
                gold=dev[i]["gold"];ok=p==gold;rare=counts[gold]<20
                out["correct"]+=int(ok);out["covered"]+=int(p is not None)
                out["rareN"]+=int(rare);out["rareCorrect"]+=int(ok and rare)
    for out in stats.values():
        out["accuracy"]=out["correct"]/len(dev)
        out["rareAccuracy"]=out["rareCorrect"]/out["rareN"] if out["rareN"] else None
    return stats

def sense_supervision(rows):
    # Separate word/sense identities even if the source reuses a sense ID.
    classes=sorted({(r["word"],r["gold"]) for r in rows})
    index={pair:i for i,pair in enumerate(classes)}
    words=sorted({w for w,_ in classes})
    word_ids={w:i for i,w in enumerate(words)}
    allowed=torch.zeros((len(words),len(classes)),dtype=torch.bool)
    for i,(w,_) in enumerate(classes):allowed[word_ids[w],i]=True
    labels=torch.tensor([index[r["word"],r["gold"]] for r in rows],dtype=torch.long)
    groups=torch.tensor([word_ids[r["word"]] for r in rows],dtype=torch.long)
    return classes,allowed,labels,groups

def masked_sense_loss(logits,allowed,labels):
    if not bool(allowed.gather(1,labels[:,None]).all()):
        raise ValueError("Gold sense absent from training inventory")
    return nn.functional.cross_entropy(logits.masked_fill(~allowed,float("-inf")),labels)

def run(train,dev,ids,initial,targets,supervision_weight=0.,evaluate_extra=None,epochs=12):
    if supervision_weight<0:raise ValueError("Invalid supervision weight")
    torch.manual_seed(0);rng=random.Random(0)
    net=ContextStudent(len(ids)+2,initial)
    head=None
    if supervision_weight:
        classes,allowed,labels,groups=sense_supervision(train)
        # Separate RNG scope retains the baseline encoder's dropout sequence.
        with torch.random.fork_rng(devices=[]):
            torch.manual_seed(1)
            head=nn.Linear(DIM,len(classes))
    params=list(net.parameters())+(list(head.parameters()) if head is not None else [])
    opt=torch.optim.AdamW(params,lr=.002,weight_decay=.01)
    ts,ds=input_rows(train,ids),input_rows(dev,ids)
    keys=sorted(targets);results=[]
    if epochs not in (6,12):raise ValueError("Invalid epoch count")
    for epoch in range(1,epochs+1):
        net.train();rng.shuffle(keys);loss_sum=0.;sense_sum=0.
        for start in range(0,len(keys),64):
            batch=keys[start:start+64]
            gold=torch.as_tensor(np.stack([targets[i] for i in batch]))
            opt.zero_grad()
            pred=net(*batch_inputs(ts,batch,rng))
            loss=nn.functional.mse_loss(pred,gold)+.25*(1-nn.functional.cosine_similarity(pred,gold,dim=1).mean())
            if head is not None:
                sense=masked_sense_loss(head(pred),allowed[groups[batch]],labels[batch])
                sense_sum+=float(sense.detach())*len(batch)
                loss=loss+supervision_weight*sense
            loss.backward();nn.utils.clip_grad_norm_(params,5.);opt.step()
            loss_sum+=float(loss.detach())*len(batch)
        print("NEURAL_STUDENT_EPOCH",epoch,loss_sum/len(keys),flush=True)
        if epoch in (6,12):
            tv,dv=predict(net,ts),predict(net,ds)
            checkpoint={"epoch":epoch,"trainLoss":loss_sum/len(keys),"trainSenseLoss":sense_sum/len(keys) if head is not None else None,"classifiers":classify(train,dev,tv,dv,DIM)}
            if evaluate_extra is not None:checkpoint["fusion"]=evaluate_extra(net,tv,dv)
            results.append(checkpoint)
    return {"supervisionWeight":supervision_weight,"trainingOnlyHeadParameters":sum(p.numel() for p in head.parameters()) if head is not None else 0,"parameters":sum(p.numel() for p in net.parameters()),"float32WeightBytes":4*sum(p.numel() for p in net.parameters()),"checkpoints":results}

def main():
    from sklearn.decomposition import PCA
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);p.add_argument("--multitask",action="store_true");p.add_argument("--export-dir");p.add_argument("--export-rank",action="store_true");a=p.parse_args()
    if a.export_rank and not a.export_dir:raise ValueError("Rank export requires encoder export")
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    chars=sorted({c for r in train for c in prepare(r["word"],r["text"])[0]})
    ids={c:i+2 for i,c in enumerate(chars)}
    vocab=tokenizer.get_vocab()
    available=[c for c in chars if c in vocab and c!=tokenizer.unk_token]
    matrix=encoder.get_input_embeddings().weight.detach().numpy()[[tokenizer.convert_tokens_to_ids(c) for c in available]]
    projection=PCA(n_components=64,svd_solver="randomized",random_state=0).fit_transform(matrix)
    projection/=np.maximum(projection.std(axis=0),1e-6)
    initial=np.random.default_rng(0).normal(0,.1,size=(len(chars)+2,64)).astype(np.float32)
    initial[0]=0
    for c,x in zip(available,projection):initial[ids[c]]=x
    tv,skips=encode(train,tokenizer,encoder,torch,np)
    del encoder
    targets=teacher_targets(train,tv);del tv
    def export_callback(net,tv,dv):
        from neural_context_export import export_context
        export_context(net,ids,dev,a.export_dir)
        if a.export_rank:
            from neural_rank_export import export_rank
            return export_rank(train,dev,tv,dv,a.export_dir)
        return {"exported":True}
    report={"format":"athenaeum-cwn-neural-context-student-research","schema":1,"teacher":MODEL,"revision":REVISION,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"train":len(train),"development":len(dev),
            "teacherTargets":len(targets),"teacherSkips":skips,"vocabulary":len(chars),"pretrainedCharacters":len(available),
            "representationDimensions":DIM,**run(train,dev,ids,initial,targets,evaluate_extra=export_callback if a.export_dir else None),
            "limitations":["Teacher encodes training rows only; no development representations used in training or PCA",
                           "Teacher residuals centered per headword with training means, then shared PCA",
                           "Student learns contextual vectors, downstream classifiers fit supervised training senses; no claim of teacher parity",
                           "Weight bytes exclude classifier, character index and runtime; no browser export",
                           "Development comparison, not independent evaluation or production assertions"]}
    if a.multitask:
        report["multitask"]=[run(train,dev,ids,initial,targets,supervision_weight=w) for w in (.5,1.)]
        report["limitations"].append("Auxiliary head trained only on training senses, masked per headword; excluded from inference parameter count and downstream classifier")
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_NEURAL_STUDENT "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

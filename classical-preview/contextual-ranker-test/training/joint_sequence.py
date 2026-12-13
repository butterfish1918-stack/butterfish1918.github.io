"""v65: joint BMES and UPOS sequence learning, not construction-level grammar."""
import argparse
import hashlib
import json
import random
from pathlib import Path
from sequence_boundaries import B,M,E,S,HARD,separator,read_ud,decode,spans
from sense_encoder import MODEL,REVISION

TAGS=tuple("ADJ ADP ADV AUX CCONJ DET INTJ NOUN NUM PART PRON PROPN SCONJ SYM VERB X".split())
TAG_ID={t:i for i,t in enumerate(TAGS)}

def read_tagged(path):
    result=[]
    for block in Path(path).read_text(encoding="utf-8").strip().split("\n\n"):
        lines=block.splitlines()
        if any("-" in l.split("\t")[0] for l in lines if l and not l.startswith("#")):continue
        tokens=[(f[1],f[3]) for l in lines if (f:=l.split("\t"))[0].isdigit()]
        if not tokens:continue
        if any(any(map(separator,t)) and not all(map(separator,t)) for t,_ in tokens):continue
        if any(any(c in HARD for c in t) and len(t)!=1 for t,_ in tokens):continue
        segments=[];part=[]
        for t,pos in tokens:
            part.append((t,pos))
            if any(c in HARD for c in t):segments.append(part);part=[]
        if part:segments.append(part)
        for segment in segments:
            if len("".join(t for t,_ in segment))>160:continue
            runs=[];chars=[];labels=[];tags=[];weights=[]
            def flush():
                if chars:runs.append(("".join(chars),tuple(labels),tuple(tags),tuple(weights)))
                chars.clear();labels.clear();tags.clear();weights.clear()
            for t,pos in segment:
                if all(map(separator,t)):flush();continue
                chars.extend(t)
                labels.extend([S] if len(t)==1 else [B]+[M]*(len(t)-2)+[E])
                tags.extend([TAG_ID.get(pos,-100)]*len(t))
                weights.extend([1/len(t)]*len(t))
            flush()
            if runs:result.append(runs)
    assert [[(t,y) for t,y,_,_ in part] for part in result]==read_ud(path),"Boundary corpus mismatch"
    return result

def evaluate(net,data,ids,torch,tag_enabled):
    net.eval()
    n=pred=gold=correct=gold_tagged=gold_tag_correct=pred_tagged=aligned_tagged=joint=0
    with torch.inference_mode():
        for part in data:
            for text,y,tags,_ in part:
                x=torch.tensor([[ids.get(c,1) for c in text]],dtype=torch.long)
                b,p=net(x,[len(text)])
                path=decode(b[0].tolist())
                a=spans(path);g=spans(y)
                correct+=len(a&g);pred+=len(a);gold+=len(g);n+=len(text)
                if not tag_enabled:continue
                scores=p[0]
                for l,r in g:
                    if tags[l]<0:continue
                    gold_tagged+=1
                    guess=int(scores[l:r].mean(0).argmax())
                    gold_tag_correct+=int(guess==tags[l])
                for l,r in a:
                    pred_tagged+=1
                    if (l,r) not in g or tags[l]<0:continue
                    aligned_tagged+=1
                    joint+=int(int(scores[l:r].mean(0).argmax())==tags[l])
    report={"segments":len(data),"characters":n,"correct":correct,"predicted":pred,"gold":gold,"segmentationF1":2*correct/(pred+gold)}
    if tag_enabled:report.update({"goldTagged":gold_tagged,"goldTagCorrect":gold_tag_correct,"goldBoundaryTagAccuracy":gold_tag_correct/gold_tagged,"predictedTagged":pred_tagged,"alignedTagged":aligned_tagged,"jointCorrect":joint,"alignedTagAccuracy":joint/aligned_tagged if aligned_tagged else None,"jointF1":2*joint/(pred_tagged+gold_tagged)})
    return report

def run(train,dev,ids,initial,torch,weight,export_dir=None):
    from torch import nn
    from torch.nn.utils.rnn import pack_padded_sequence,pad_packed_sequence
    class Net(nn.Module):
        def __init__(self):
            super().__init__()
            self.embedding=nn.Embedding(len(ids)+2,64,padding_idx=0)
            with torch.no_grad():self.embedding.weight.copy_(torch.as_tensor(initial))
            self.rnn=nn.LSTM(64,64,batch_first=True,bidirectional=True)
            self.dropout=nn.Dropout(.2)
            self.out=nn.Linear(128,4)
            self.pos=nn.Linear(128,len(TAGS))
        def forward(self,x,lengths):
            v=self.dropout(self.embedding(x))
            packed=pack_padded_sequence(v,lengths,batch_first=True,enforce_sorted=False)
            h,_=self.rnn(packed);h,_=pad_packed_sequence(h,batch_first=True,total_length=x.shape[1])
            h=self.dropout(h)
            return self.out(h),self.pos(h)
    torch.manual_seed(0);rng=random.Random(0)
    net=Net();optimizer=torch.optim.AdamW(net.parameters(),lr=.003,weight_decay=.01)
    samples=[r for part in train+train for r in part]
    results=[]
    for epoch in range(1,7):
        net.train();rng.shuffle(samples)
        for start in range(0,len(samples),64):
            batch=samples[start:start+64];lengths=[len(t) for t,_,_,_ in batch]
            shape=(len(batch),max(lengths))
            x=torch.zeros(shape,dtype=torch.long);y=torch.full(shape,-100,dtype=torch.long)
            pos=torch.full(shape,-100,dtype=torch.long);w=torch.zeros(shape)
            for i,(text,labels,tags,weights) in enumerate(batch):
                vals=[ids.get(c,1) for c in text]
                vals=[1 if rng.random()<.03 else v for v in vals]
                x[i,:len(vals)]=torch.tensor(vals);y[i,:len(vals)]=torch.tensor(labels)
                pos[i,:len(vals)]=torch.tensor(tags);w[i,:len(vals)]=torch.tensor(weights)
            optimizer.zero_grad();b,p=net(x,lengths)
            boundary=nn.functional.cross_entropy(b.reshape(-1,4),y.reshape(-1),ignore_index=-100)
            tag=nn.functional.cross_entropy(p.reshape(-1,len(TAGS)),pos.reshape(-1),ignore_index=-100,reduction="none").reshape(shape)
            loss=boundary+weight*(tag*w).sum()/(w*(pos!=-100)).sum().clamp(min=1)
            loss.backward();nn.utils.clip_grad_norm_(net.parameters(),5.);optimizer.step()
        print("JOINT_EPOCH",weight,epoch,flush=True)
        if epoch in (3,6):results.append({"epoch":epoch,**evaluate(net,dev,ids,torch,weight>0)})
    if export_dir:
        from joint_export import export_joint
        export_joint(net,ids,dev,torch,export_dir)
    return {"tagWeight":weight,"parameterCount":sum(p.numel() for p in net.parameters()),"checkpoints":results}

def main():
    import numpy as np
    import torch
    from sklearn.decomposition import PCA
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser()
    for name in ("train","dev","report"):p.add_argument("--"+name,required=True)
    p.add_argument("--export-dir")
    a=p.parse_args();train=read_tagged(a.train);dev=read_tagged(a.dev)
    chars=sorted({c for part in train for text,_,_,_ in part for c in text})
    ids={c:i+2 for i,c in enumerate(chars)}
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tok=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    available=[c for c in chars if c in tok.get_vocab()]
    matrix=encoder.get_input_embeddings().weight.detach().numpy()[[tok.convert_tokens_to_ids(c) for c in available]]
    projected=PCA(n_components=64,svd_solver="randomized",random_state=0).fit_transform(matrix)
    projected/=np.maximum(projected.std(axis=0),1e-6)
    initial=np.random.default_rng(0).normal(0,.1,size=(len(chars)+2,64)).astype(np.float32);initial[0]=0
    for c,x in zip(available,projected):initial[ids[c]]=x
    del encoder
    report={"format":"athenaeum-joint-bmes-upos-research","schema":1,"sourceHashes":{k:hashlib.sha256(Path(getattr(a,k)).read_bytes()).hexdigest() for k in ("train","dev")},"trainSegments":len(train),"devSegments":len(dev),"tags":TAGS,"results":[run(train,dev,ids,initial,torch,1.,export_dir=a.export_dir)] if a.export_dir else [run(train,dev,ids,initial,torch,w) for w in (0,.25,1.)],"limitations":["UPOS classification, not grammatical construction interpretation","Known development split, not independent test","Matched architecture, training data and schedule; tag weight is the experimental variable","No export, deployment, or dictionary sense assertion"]}
    Path(a.report).write_text(json.dumps(report)+"\n")
    print("JOINT_SEQUENCE "+json.dumps(report),flush=True)
if __name__=="__main__":main()

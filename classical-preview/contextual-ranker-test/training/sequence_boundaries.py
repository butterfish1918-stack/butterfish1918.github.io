"""v62: supervised bidirectional BMES segmentation, research only."""
import argparse
import collections
import hashlib
import json
import random
import unicodedata
from pathlib import Path
from sense_encoder import MODEL,REVISION

# B/M/E/S, constrained transitions and endpoints.
B,M,E,S=range(4)
TRANS={B:(M,E),M:(M,E),E:(B,S),S:(B,S)}
HARD=set("。！？!?；;\r\n")

def separator(c):return c.isspace() or unicodedata.category(c)[0] in "PZ"

def read_ud(path):
    sentences=[]
    for block in Path(path).read_text(encoding="utf-8").strip().split("\n\n"):
        lines=block.splitlines()
        if any("-" in l.split("\t")[0] for l in lines if l and not l.startswith("#")):continue
        tokens=[l.split("\t")[1] for l in lines if l.split("\t")[0].isdigit()]
        if not tokens:continue
        if any(any(map(separator,t)) and not all(map(separator,t)) for t in tokens):continue
        if any(any(c in HARD for c in t) and len(t)!=1 for t in tokens):continue
        segments=[];part=[]
        for t in tokens:
            part.append(t)
            if any(c in HARD for c in t):
                segments.append(part);part=[]
        if part:segments.append(part)
        for segment in segments:
            if len("".join(segment))>160:continue
            runs=[];chars=[];labels=[]
            def flush():
                if chars:runs.append(("".join(chars),tuple(labels)))
                chars.clear();labels.clear()
            for t in segment:
                if all(map(separator,t)):flush();continue
                chars.extend(t);labels.extend([S] if len(t)==1 else [B]+[M]*(len(t)-2)+[E])
            flush()
            if runs:sentences.append(runs)
    return sentences

def pseudo_runs(path,denied,limit=4000):
    from sense_learn import signature
    accepted=[];seen=set(denied)
    for line in Path(path).read_text(encoding="utf-8").splitlines():
        row=json.loads(line)
        if row.get("boundaryEvidence")!="exact-span agreement: spacy+ jieba" or row.get("offsetUnit")!="Unicode code point":raise ValueError("Unexpected annotation provenance")
        tokens=row["tokens"]
        if not tokens:continue
        forms=[t["form"] for t in tokens]
        text="".join(forms);at=0
        for t in tokens:
            if not t["form"] or t["start"]!=at or t["end"]!=at+len(t["form"]):raise ValueError("Invalid source offsets")
            at=t["end"]
        if len(text)>160 or any(any(map(separator,t)) and not all(map(separator,t)) for t in forms):continue
        key=signature(text)
        if not key or key in seen:continue
        seen.add(key)
        runs=[];chars=[];labels=[]
        def flush():
            if chars:runs.append(("".join(chars),tuple(labels)))
            chars.clear();labels.clear()
        for t in forms:
            if all(map(separator,t)):flush();continue
            chars.extend(t);labels.extend([S] if len(t)==1 else [B]+[M]*(len(t)-2)+[E])
        flush()
        if runs:accepted.append((hashlib.sha256(("v63:"+key).encode()).hexdigest(),runs))
    return [runs for _,runs in sorted(accepted,key=lambda x:x[0])[:limit]]

def decode(logits):
    if not len(logits):return []
    scores=[float(logits[0][i]) if i in (B,S) else float("-inf") for i in range(4)]
    parents=[]
    for row in logits[1:]:
        back=[];new=[]
        for state in range(4):
            prev=max((p for p in range(4) if state in TRANS[p]),key=lambda p:scores[p])
            back.append(prev);new.append(scores[prev]+float(row[state]))
        parents.append(back);scores=new
    last=max((E,S),key=lambda p:scores[p])
    path=[last]
    for back in reversed(parents):path.append(back[path[-1]])
    return list(reversed(path))

def spans(labels):
    out=set();start=0
    for i,tag in enumerate(labels):
        if tag in (E,S):out.add((start,i+1));start=i+1
    if start!=len(labels):raise ValueError("Unclosed word")
    return out

def evaluate(net,examples,ids,torch):
    net.eval();correct=pred=gold=exact=0
    with torch.inference_mode():
        for part in examples:
            same=True
            for text,y in part:
                x=torch.tensor([[ids.get(c,1) for c in text]],dtype=torch.long)
                logits=net(x,[len(text)])[0].tolist()
                a=spans(decode(logits));b=spans(y)
                correct+=len(a&b);pred+=len(a);gold+=len(b);same &= a==b
            exact+=int(same)
    return {"segments":len(examples),"correct":correct,"predicted":pred,"gold":gold,"precision":correct/pred,"recall":correct/gold,"f1":2*correct/(pred+gold),"exact":exact}

def run(train,dev,ids,initial,torch,seed,export_dir=None):
    from torch import nn
    from torch.nn.utils.rnn import pack_padded_sequence,pad_packed_sequence
    class Net(nn.Module):
        def __init__(self):
            super().__init__()
            self.embedding=nn.Embedding(len(ids)+2,64,padding_idx=0)
            if initial is not None:
                with torch.no_grad():self.embedding.weight.copy_(torch.as_tensor(initial))
            self.rnn=nn.LSTM(64,64,batch_first=True,bidirectional=True)
            self.dropout=nn.Dropout(.2)
            self.out=nn.Linear(128,4)
        def forward(self,x,lengths):
            v=self.dropout(self.embedding(x))
            packed=pack_padded_sequence(v,lengths,batch_first=True,enforce_sorted=False)
            h,_=self.rnn(packed);h,_=pad_packed_sequence(h,batch_first=True,total_length=x.shape[1])
            return self.out(self.dropout(h))
    torch.manual_seed(seed);rng=random.Random(seed)
    net=Net();optimizer=torch.optim.AdamW(net.parameters(),lr=.003,weight_decay=.01)
    samples=[run for sentence in train for run in sentence]
    checkpoints=[]
    for epoch in range(1,13):
        net.train();rng.shuffle(samples)
        total=0;count=0
        for start in range(0,len(samples),64):
            batch=samples[start:start+64];lengths=[len(t) for t,_ in batch]
            width=max(lengths)
            x=torch.zeros((len(batch),width),dtype=torch.long)
            y=torch.full((len(batch),width),-100,dtype=torch.long)
            for i,(text,labels) in enumerate(batch):
                vals=[ids.get(c,1) for c in text]
                # Random unknown-character replacement, train only.
                vals=[1 if rng.random()<.03 else v for v in vals]
                x[i,:len(vals)]=torch.tensor(vals);y[i,:len(vals)]=torch.tensor(labels)
            optimizer.zero_grad()
            logits=net(x,lengths)
            loss=nn.functional.cross_entropy(logits.reshape(-1,4),y.reshape(-1),ignore_index=-100)
            loss.backward();nn.utils.clip_grad_norm_(net.parameters(),5.);optimizer.step()
            total+=float(loss.detach())*sum(lengths);count+=sum(lengths)
        print("BMES_EPOCH",epoch,total/count,flush=True)
        if epoch in (6,12):checkpoints.append({"epoch":epoch,"loss":total/count,"development":evaluate(net,dev,ids,torch)})
        if epoch==6 and export_dir:
            from sequence_export import export_checkpoint
            export_checkpoint(net,ids,dev,torch,export_dir)
    return {"checkpoints":checkpoints,"parameterCount":sum(p.numel() for p in net.parameters())}

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    from sklearn.decomposition import PCA
    p=argparse.ArgumentParser()
    for name in ("train","dev","report"):p.add_argument("--"+name,required=True)
    p.add_argument("--pseudo")
    p.add_argument("--export-dir")
    a=p.parse_args()
    train=read_ud(a.train);dev=read_ud(a.dev)
    if not train or not dev:raise ValueError("Empty corpus")
    chars=sorted({c for part in train for text,_ in part for c in text})
    ids={c:i+2 for i,c in enumerate(chars)}
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    available=[c for c in chars if c in tokenizer.get_vocab()]
    matrix=encoder.get_input_embeddings().weight.detach().numpy()[[tokenizer.convert_tokens_to_ids(c) for c in available]]
    projected=PCA(n_components=64,svd_solver="randomized",random_state=0).fit_transform(matrix)
    projected/=np.maximum(projected.std(axis=0),1e-6)
    initial=np.random.default_rng(0).normal(0,.1,size=(len(chars)+2,64)).astype(np.float32)
    initial[0]=0
    for c,x in zip(available,projected):initial[ids[c]]=x
    del encoder
    pseudo=[]
    if a.export_dir:
        if a.pseudo:raise ValueError("Export uses frozen repeated-gold configuration")
        results=[{"method":"repeated-gold",**run(train+train,dev,ids,initial,torch,0,export_dir=a.export_dir)}]
    elif a.pseudo:
        from sense_learn import signature
        denied={signature("".join(t for t,_ in part)) for part in train+dev}
        pseudo=pseudo_runs(a.pseudo,denied)
        if len(pseudo)!=4000:raise ValueError("Insufficient screened pseudo annotations")
        results=[{"method":"repeated-gold",**run(train+train,dev,ids,initial,torch,0)},{"method":"gold-plus-pseudo",**run(train+train+pseudo,dev,ids,initial,torch,0)}]
    else:
        results=[{"method":"random-init",**run(train,dev,ids,None,torch,0)},{"method":"pretrained-init",**run(train,dev,ids,initial,torch,0)}]
    report={"format":"athenaeum-bmes-sequence-research","schema":1,"sourceHashes":{k:hashlib.sha256(Path(getattr(a,k)).read_bytes()).hexdigest() for k in ("train","dev")},
            "trainingSegments":len(train),"trainingRuns":sum(map(len,train)),"developmentSegments":len(dev),"trainingCharacters":sum(len(t) for s in train for t,_ in s),"vocabulary":len(ids),"pretrainedCharacters":len(available),"pseudoSentences":len(pseudo),"pseudoCharacters":sum(len(t) for s in pseudo for t,_ in s),"pseudoUnknownCharacters":sum(c not in ids for s in pseudo for t,_ in s for c in t),"results":results,
            "limitations":["Additional two-teacher labels are noisy; same gold-only vocabulary and architecture; differing optimization step counts" if a.pseudo else "Gold-only training; not a matched comparison with earlier pseudo-label augmented model","Development only; no official test read; compare denominator before comparing F1","Constrained BMES decoding; no dictionary senses or grammar interpretation","Pretrained source overlap not ruled out; no model distribution or app activation"]}
    Path(a.report).write_text(json.dumps(report)+"\n")
    print("BMES_SEQUENCE "+json.dumps(report),flush=True)
if __name__=="__main__":main()

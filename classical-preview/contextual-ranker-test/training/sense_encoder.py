"""v46: frozen Chinese BERT contextual target representations; research only."""
import collections
import hashlib
import math
from pathlib import Path
from sense_learn import occurrence, rank

MODEL="google-bert/bert-base-chinese"
REVISION="fe4597de61f98f8c8d55495e5f5f7edc4947e396"

def prepare(word,text):
    pair=occurrence(word,text)
    if pair is None:return None
    left,right=pair
    left=left[-24:];right=right[:24]
    return left+word+right,len(left),len(left)+len(word)

def target_indices(offsets,start,end):
    indices=[i for i,(a,b) in enumerate(offsets) if b>a and a<end and b>start]
    if not indices:return []
    # Require all target code points to be represented and no token crossing the target boundary.
    covered=set()
    for i in indices:
        a,b=offsets[i]
        if a<start or b>end:return []
        covered.update(range(a,b))
    return indices if covered==set(range(start,end)) else []

def encode(rows,tokenizer,encoder,torch,np,batch_size=32):
    results={};skips=collections.Counter()
    for first in range(0,len(rows),batch_size):
        batch=[]
        for i in range(first,min(first+batch_size,len(rows))):
            p=prepare(rows[i]["word"],rows[i]["text"])
            if p is None:skips["invalid_occurrence"]+=1;continue
            batch.append((i,p))
        if not batch:continue
        encoded=tokenizer([p[0] for _,p in batch],padding=True,truncation=True,max_length=80,return_offsets_mapping=True,return_tensors="pt")
        offsets=encoded.pop("offset_mapping").tolist()
        with torch.inference_mode():
            hidden=encoder(**encoded,output_hidden_states=True).hidden_states
            states=torch.stack(hidden[-4:]).mean(0)
        for j,(i,(_,start,end)) in enumerate(batch):
            ix=target_indices(offsets[j],start,end)
            if not ix:skips["unmapped_target"]+=1;continue
            if any(int(encoded["input_ids"][j,k])==tokenizer.unk_token_id for k in ix):
                skips["unknown_target"]+=1;continue
            vector=states[j,ix].mean(0).numpy().astype(np.float32)
            if not np.isfinite(vector).all():raise ValueError("Invalid embedding")
            results[i]=vector
        if first%2048==0:print("ENCODER_PROGRESS",first,len(rows),flush=True)
    return results,dict(skips)

def evaluate(train,dev,baseline,train_vectors,dev_vectors,np):
    # Center representations using each headword's TRAINING examples only.
    groups=collections.defaultdict(list)
    for i,x in train_vectors.items():groups[train[i]["word"]].append((train[i]["gold"],x))
    models={}
    for word,items in groups.items():
        mean=np.mean([x for _,x in items],axis=0)
        by=collections.defaultdict(list)
        for sid,x in items:
            z=x-mean;norm=np.linalg.norm(z)
            if norm>1e-8:by[sid].append(z/norm)
        profiles={}
        for sid,vecs in by.items():
            p=np.mean(vecs,axis=0);norm=np.linalg.norm(p)
            if norm>1e-8:profiles[sid]=(p/norm,len(vecs))
        models[word]=(mean,profiles)
    variants=[("statistical",0),("encoder-hybrid",4),("encoder-hybrid",8),("encoder-hybrid",16)]
    stats=[{"method":m,"weight":w,"correct":0,"matchedCorrect":0,"gates":{str(t):{"asserted":0,"correct":0} for t in (0,1,2,4,8)}} for m,w in variants]
    matched=0
    for i,r in enumerate(dev):
        word=r["word"];gold=r["gold"];base=rank(baseline,word,r["text"],.5)
        if not base:continue
        available=i in dev_vectors and word in models
        profiles={}
        if available:
            mean,profiles=models[word]
            z=dev_vectors[i]-mean;norm=np.linalg.norm(z)
            available=norm>1e-8 and len(profiles)>1
            if available:z=z/norm
        matched+=int(available)
        for out in stats:
            weight=out["weight"];scored=[]
            for sid,score,evidence in base:
                cosine=0.
                if available and sid in profiles:
                    p,n=profiles[sid]
                    # Shrink sparse prototypes; missing representations supply no positive evidence.
                    cosine=float(np.dot(z,p))*n/(n+3)
                scored.append((sid,score+weight*cosine,evidence,cosine))
            scored.sort(key=lambda x:(-x[1],x[0]))
            ok=scored[0][0]==gold;out["correct"]+=int(ok)
            if available:out["matchedCorrect"]+=int(ok)
            if len(scored)<2 or not (scored[0][2] or abs(scored[0][3])>0):continue
            margin=scored[0][1]-scored[1][1]
            for t,g in out["gates"].items():
                if margin>=float(t):g["asserted"]+=1;g["correct"]+=int(ok)
    for out in stats:
        out["accuracy"]=out["correct"]/len(dev)
        out["matchedAccuracy"]=out["matchedCorrect"]/matched if matched else None
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return {"development":len(dev),"matched":matched,"prototypeSenses":sum(len(p) for _,p in models.values()),"candidates":stats}

def run(train,dev,baseline):
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer, AutoModel
    torch.set_num_threads(4)
    torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    if not tokenizer.is_fast:raise ValueError("Fast tokenizer required")
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    hashes={}
    for f in sorted(Path(path).iterdir()):
        if f.is_file():
            h=hashlib.sha256()
            with f.open("rb") as stream:
                for chunk in iter(lambda:stream.read(1024*1024),b""):h.update(chunk)
            hashes[f.name]=h.hexdigest()
    t,ts=encode(train,tokenizer,encoder,torch,np)
    d,ds=encode(dev,tokenizer,encoder,torch,np)
    if not t or not d:raise ValueError("No contextual embeddings")
    result=evaluate(train,dev,baseline,t,d,np)
    result.update({"model":MODEL,"revision":REVISION,"license":"Apache-2.0","fileSha256":hashes,"trainEncoded":len(t),"devEncoded":len(d),"trainSkips":ts,"devSkips":ds,"scope":"frozen encoder; development only; training-only prototypes; no gold POS or candidate definitions at prediction; pretrained-source overlap not ruled out; no browser deployment"})
    return result

"""v51: frozen encoder candidate matching across unseen headwords; research only."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
from micls_learn import read_micls
from micls_transfer import pair_features
from sense_learn import split_rows, group_key
from sense_encoder import MODEL, REVISION, encode

def bounded(rows,n,salt):
    return sorted(rows,key=lambda r:hashlib.sha256((salt+r["word"]+"\0"+group_key(r)).encode()).hexdigest())[:n]

def select(rows):
    train,dev=split_rows(rows)
    held={r["word"] for r in rows if int(hashlib.sha256(("v50-word:"+r["word"]).encode()).hexdigest()[:16],16)%5==0}
    evaluation=[r for r in dev if r["word"] in held and len(r["candidates"])>1]
    denied={group_key(r) for r in evaluation}
    fitting=[r for r in train if r["word"] not in held and group_key(r) not in denied and len(r["candidates"])>1]
    fitting=bounded(fitting,4000,"v51-train")
    evaluation=bounded(evaluation,1200,"v51-dev")
    assert not {r["word"] for r in fitting}&{r["word"] for r in evaluation}
    assert not {group_key(r) for r in fitting}&{group_key(r) for r in evaluation}
    return fitting,evaluation

def definition_vectors(ids,profiles,tokenizer,encoder,torch,np):
    out={}
    for start in range(0,len(ids),32):
        batch=ids[start:start+32]
        strings=[profiles[s]["definition"] for s in batch]
        tokens=tokenizer(strings,padding=True,truncation=True,max_length=64,return_special_tokens_mask=True,return_tensors="pt")
        special=tokens.pop("special_tokens_mask")
        with torch.inference_mode():
            layers=encoder(**tokens,output_hidden_states=True).hidden_states
            h=torch.stack(layers[-4:]).mean(0)
            mask=(tokens["attention_mask"].bool() & ~special.bool()).unsqueeze(-1)
            pooled=(h*mask).sum(1)/mask.sum(1).clamp(min=1)
        for sid,x in zip(batch,pooled.numpy()):
            if not np.isfinite(x).all():raise ValueError("Nonfinite definition representation")
            out[sid]=x.astype(np.float32)
        if start%2048==0:print("DEFINITION_PROGRESS",start,len(ids),flush=True)
    return out

def dense_pair(x,y,mean_x,mean_y,np):
    x=x-mean_x;y=y-mean_y
    x=x/max(float(np.linalg.norm(x)),1e-8)
    y=y/max(float(np.linalg.norm(y)),1e-8)
    return np.concatenate(([float(np.dot(x,y))],x*y,np.abs(x-y))).astype(np.float32)

def experiment(train,dev,profiles,tvec,dvec,defs,np):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    if not train or not dev or not tvec or not dvec:raise ValueError("Empty encoder partition")
    mean_x=np.mean(list(tvec.values()),axis=0)
    train_ids=sorted({s for r in train for s in r["candidates"]})
    mean_y=np.mean([defs[s] for s in train_ids],axis=0)
    def pairs(rows,vec):
        lex=[];dense=[];labels=[];weights=[];groups=[]
        for i,r in enumerate(rows):
            candidates=sorted(r["candidates"])
            if i not in vec or len(candidates)<2:continue
            a=len(labels)
            for s in candidates:
                lex.append(pair_features(r,profiles[s]))
                dense.append(dense_pair(vec[i],defs[s],mean_x,mean_y,np))
                positive=s==r["gold"]
                labels.append(int(positive));weights.append(.5 if positive else .5/(len(candidates)-1))
            groups.append((a,len(labels)))
        return lex,np.stack(dense),np.array(labels),np.array(weights),groups
    a,ax,ay,aw,ag=pairs(train,tvec);b,bx,by,bw,bg=pairs(dev,dvec)
    v=DictVectorizer(sparse=True);al=v.fit_transform(a);bl=v.transform(b)
    results=[]
    for name,x,z in (("lexical",al,bl),("encoder",csr_matrix(ax),csr_matrix(bx)),("hybrid",hstack([al,csr_matrix(ax)],format="csr"),hstack([bl,csr_matrix(bx)],format="csr"))):
        clf=LogisticRegression(C=1,max_iter=300,solver="lbfgs",random_state=0)
        clf.fit(x,ay,sample_weight=aw)
        scores=clf.decision_function(z)
        correct=0
        gates={str(m):{"asserted":0,"correct":0} for m in (0,.25,.5,1,2,4)}
        for start,end in bg:
            order=np.argsort(-scores[start:end],kind="stable")
            ok=bool(by[start+order[0]])
            correct+=ok
            margin=float(scores[start+order[0]]-scores[start+order[1]])
            for m,g in gates.items():
                if margin>=float(m):g["asserted"]+=1;g["correct"]+=ok
        for g in gates.values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
        results.append({"method":name,"correct":correct,"accuracyAll":correct/len(dev),"accuracyEncoded":correct/len(bg),"gates":gates})
    return {"trainingPairs":len(ay),"evaluationPairs":len(by),"trainEncoded":len(ag),"devEncoded":len(bg),"results":results}

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,_,profiles=read_micls(a.train,include_profiles=True)
    train,dev=select(rows)
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    tv,ts=encode(train,tokenizer,encoder,torch,np)
    dv,ds=encode(dev,tokenizer,encoder,torch,np)
    ids=sorted({s for r in train+dev for s in r["candidates"]})
    defs=definition_vectors(ids,profiles,tokenizer,encoder,torch,np)
    result=experiment(train,dev,profiles,tv,dv,defs,np)
    report={"format":"athenaeum-micls-encoder-research","schema":1,"sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"model":MODEL,"revision":REVISION,"train":len(train),"development":len(dev),"definitionProfiles":len(defs),"trainSkips":ts,"devSkips":ds,"experiment":result,"limitations":["Candidate sets supplied; all evaluated headwords withheld from fitting","Bounded deterministic sample; identical encoded cases for all models; not directly comparable to full v50 training","Official test untouched; pretrained overlap and near duplicates not ruled out","No production deployment"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("MICLS_ENCODER "+json.dumps(report,ensure_ascii=False))
if __name__=="__main__":main()

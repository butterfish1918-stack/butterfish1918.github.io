"""v84: discriminative contextual representations, matched CWN development controls."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,fit
from sense_discriminative import vector
from sense_encoder import MODEL,REVISION,encode,evaluate

# Fixed before the run. Scale controls relative regularization of contextual features.
VARIANTS=(("lexical",0.,4.),("contextual",4.,4.),("contextual",16.,4.),
          ("hybrid",4.,4.),("hybrid",16.,4.),("hybrid",16.,1.))

def centered_vectors(train_ids,dev_ids,tv,dv,np,dim=768):
    # No development vectors contribute to centering or normalization statistics.
    source=[tv[i] for i in train_ids if i in tv]
    mean=np.mean(source,axis=0,dtype=np.float64) if source else None
    def transform(indices,vectors):
        out=np.zeros((len(indices),dim+1),dtype=np.float32)
        if mean is None:return out
        for j,i in enumerate(indices):
            if i not in vectors:continue
            x=np.asarray(vectors[i],dtype=np.float64)-mean
            n=np.linalg.norm(x)
            if n>1e-8:
                out[j,:dim]=x/n
                out[j,dim]=1.
        return out
    return transform(train_ids,tv),transform(dev_ids,dv)

def experiment(train,dev,tv,dv,np,dim=768):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    for i,r in enumerate(train):by[r["word"]].append(i)
    for i,r in enumerate(dev):ev[r["word"]].append(i)
    results=[{"method":name,"contextScale":scale,"C":C,"correct":0,"covered":0,
              "unseenGold":0,"encodedCorrect":0,"encodedCount":0,"perWord":[],
              "gates":{str(m):{"asserted":0,"correct":0} for m in (0,.2,.4,.6,.8,.9)}}
             for name,scale,C in VARIANTS]
    for word,examples in sorted(ev.items()):
        ids=by.get(word,[]);labels=[train[i]["gold"] for i in ids];classes=set(labels)
        a,b=centered_vectors(ids,examples,tv,dv,np,dim)
        if len(classes)>1:
            v=DictVectorizer(sparse=True)
            x=v.fit_transform([vector(word,train[i]["text"]) for i in ids])
            z=v.transform([vector(word,dev[i]["text"]) for i in examples])
        unseen=sum(dev[i]["gold"] not in classes for i in examples)
        for out in results:
            name,scale,C=out["method"],out["contextScale"],out["C"]
            correct=0;encoded_correct=0
            if len(classes)==1:
                for j,i in enumerate(examples):
                    ok=labels[0]==dev[i]["gold"];correct+=int(ok);encoded_correct+=int(ok and b[j,-1]>0)
            elif len(classes)>1:
                if name=="lexical":xx,zz=x,z
                elif name=="contextual":xx,zz=csr_matrix(a*scale),csr_matrix(b*scale)
                else:
                    xx=hstack([x,csr_matrix(a*scale)],format="csr")
                    zz=hstack([z,csr_matrix(b*scale)],format="csr")
                clf=LogisticRegression(C=C,max_iter=400,solver="lbfgs",random_state=0).fit(xx,labels)
                probs=clf.predict_proba(zz)
                for j,i in enumerate(examples):
                    order=np.argsort(-probs[j],kind="stable");best,second=order[:2]
                    ok=str(clf.classes_[best])==dev[i]["gold"];correct+=int(ok)
                    encoded_correct+=int(ok and b[j,-1]>0)
                    if zz[j].nnz==0:continue
                    margin=float(probs[j,best]-probs[j,second])
                    for m,g in out["gates"].items():
                        if margin>=float(m):g["asserted"]+=1;g["correct"]+=int(ok)
            out["correct"]+=correct
            out["covered"]+=len(examples) if ids else 0
            out["unseenGold"]+=unseen
            out["encodedCorrect"]+=encoded_correct
            out["encodedCount"]+=int(np.count_nonzero(b[:,-1]))
            out["perWord"].append({"word":word,"n":len(examples),"correct":correct})
    for out in results:
        out["accuracy"]=out["correct"]/len(dev)
        out["encodedAccuracy"]=out["encodedCorrect"]/out["encodedCount"] if out["encodedCount"] else None
        out["macroWordAccuracy"]=sum(w["correct"]/w["n"] for w in out["perWord"])/len(out["perWord"])
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return results

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    tv,ts=encode(train,tokenizer,encoder,torch,np);dv,ds=encode(dev,tokenizer,encoder,torch,np)
    if not tv or not dv:raise ValueError("No contextual representations")
    dim=encoder.config.hidden_size
    del encoder
    report={"format":"athenaeum-contextual-discriminative-research","schema":1,"model":MODEL,"revision":REVISION,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"train":len(train),"development":len(dev),
            "encodedTrain":len(tv),"encodedDevelopment":len(dv),"trainSkips":ts,"developmentSkips":ds,"dimensions":dim,
            "prototypeControl":evaluate(train,dev,fit(train),tv,dv,np),
            "results":experiment(train,dev,tv,dv,np,dim),
            "limitations":["Frozen contextual encoder; no fine-tuning","Development ablation, not independent test; no production assertions","Headword-specific training labels only; unseen gold senses count as errors","Missing representations supply zero contextual features; hybrid retains lexical evidence","Pretrained corpus overlap not ruled out; BERT required during this teacher experiment"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_CONTEXTUAL_DISCRIMINATIVE "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

"""v90: matched contextual training with dictionary examples and frequency balancing."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,group_key,signature
from sense_gloss import inventory
from sense_example_expansion import expand_examples,combined_weights
from sense_contextual import centered_vectors
from sense_discriminative import vector
from sense_encoder import MODEL,REVISION,encode

# Fixed hybrid architecture. Separate ablations for augmentation and balancing.
VARIANTS=((0.,0.),(0.,.5),(0.,1.),(.25,0.),(1.,0.),(.25,1.),(1.,1.))
CONTEXT_SCALE=16.
C=4.
BUCKETS=("unseen","1-4","5-19","20-99","100+")

def bucket(n):
    return "unseen" if not n else "1-4" if n<5 else "5-19" if n<20 else "20-99" if n<100 else "100+"

def experiment(train,dev,extra,tv,dv,ev,np,dim=768):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    rows=train+extra
    vectors=dict(tv)
    vectors.update({len(train)+i:x for i,x in ev.items()})
    by=collections.defaultdict(list);add=collections.defaultdict(list);tests=collections.defaultdict(list)
    for i,r in enumerate(train):by[r["word"]].append(i)
    for i,r in enumerate(extra):add[r["word"]].append(len(train)+i)
    for i,r in enumerate(dev):tests[r["word"]].append(i)
    results=[{"exampleWeight":w,"balanceExponent":e,"correct":0,"covered":0,
              "unseenGoldAfterExpansion":0,"addedRows":0,
              "strata":{k:{"n":0,"correct":0} for k in BUCKETS},
              "gates":{str(t):{"asserted":0,"correct":0} for t in (0,.4,.6,.8,.9)}}
             for w,e in VARIANTS]
    for word,examples in sorted(tests.items()):
        original=by.get(word,[]);counts=collections.Counter(rows[i]["gold"] for i in original)
        # Reuse design matrices across weight variants; only fitting weights change.
        for augmented in (False,True):
            ids=original+(add.get(word,[]) if augmented else [])
            labels=[rows[i]["gold"] for i in ids];classes=set(labels)
            if len(classes)>1:
                a,b=centered_vectors(ids,examples,vectors,dv,np,dim)
                v=DictVectorizer(sparse=True)
                x=v.fit_transform([vector(word,rows[i]["text"]) for i in ids])
                z=v.transform([vector(word,dev[i]["text"]) for i in examples])
                x=hstack([x,csr_matrix(a*CONTEXT_SCALE)],format="csr")
                z=hstack([z,csr_matrix(b*CONTEXT_SCALE)],format="csr")
            for out in results:
                w,e=out["exampleWeight"],out["balanceExponent"]
                if bool(w)!=augmented:continue
                out["addedRows"]+=len(ids)-len(original)
                predictions=[None]*len(examples);probs=None
                if len(classes)==1:predictions=[labels[0]]*len(examples)
                elif len(classes)>1:
                    weights=combined_weights(labels,len(original),w or 1.,e,np)
                    clf=LogisticRegression(C=C,max_iter=400,solver="lbfgs",random_state=0).fit(x,labels,sample_weight=weights)
                    probs=clf.predict_proba(z)
                    predictions=clf.classes_[np.argmax(probs,axis=1)]
                for j,i in enumerate(examples):
                    gold=dev[i]["gold"];ok=predictions[j]==gold
                    s=out["strata"][bucket(counts[gold])];s["n"]+=1;s["correct"]+=int(ok)
                    out["correct"]+=int(ok);out["covered"]+=int(predictions[j] is not None)
                    out["unseenGoldAfterExpansion"]+=int(gold not in classes)
                    if probs is not None and z[j].nnz:
                        order=np.argsort(-probs[j],kind="stable");margin=float(probs[j,order[0]]-probs[j,order[1]])
                        for threshold,g in out["gates"].items():
                            if margin>=float(threshold):g["asserted"]+=1;g["correct"]+=int(ok)
    for out in results:
        out["accuracy"]=out["correct"]/len(dev)
        out["inventoryCeiling"]=1-out["unseenGoldAfterExpansion"]/len(dev)
        for s in out["strata"].values():s["accuracy"]=s["correct"]/s["n"] if s["n"] else None
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return results

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    from opencc import OpenCC
    from functools import lru_cache
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    convert=lru_cache(maxsize=32768)(OpenCC("t2s").convert)
    def canon(s):return signature("".join(convert(c) for c in s))
    profiles,excluded=inventory(a.train,{group_key(r) for r in rows})
    extra,rejected=expand_examples(profiles,rows,canon)
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    tv,ts=encode(train,tokenizer,encoder,torch,np)
    dv,ds=encode(dev,tokenizer,encoder,torch,np)
    ev,es=encode(extra,tokenizer,encoder,torch,np)
    if not tv or not dv or not ev:raise ValueError("Missing contextual representations")
    dim=encoder.config.hidden_size
    del encoder
    report={"format":"athenaeum-cwn-contextual-expansion-research","schema":1,"model":MODEL,"revision":REVISION,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"train":len(train),"development":len(dev),
            "extraExamples":len(extra),"excludedExact":excluded,"rejected":rejected,
            "encoded":{"train":len(tv),"development":len(dv),"extra":len(ev)},"skips":{"train":ts,"development":ds,"extra":es},
            "contextScale":CONTEXT_SCALE,"C":C,"results":experiment(train,dev,extra,tv,dv,ev,np,dim),
            "limitations":["Fixed contextual hybrid, not a claim that the scale is optimal",
                           "Centering learned from training rows only; augmented variants include screened dictionary examples",
                           "Weak supervision from the same dictionary source; normalized exact overlap screened, near duplicates not ruled out",
                           "Support strata fixed by original training counts; no gold metadata used in inference",
                           "Development experiment requiring BERT, no offline export or production assertions"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_CONTEXTUAL_EXPANSION "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

"""v91: cross-fitted discriminative teacher and matched encoder-free students."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,group_key
from sense_distill import fold,crossfit
from sense_contextual import centered_vectors
from sense_discriminative import vector
from sense_static import vocabulary,build_table,experiment
from sense_encoder import MODEL,REVISION,encode

CONTEXT_SCALE=16.
C=4.
TEMPERATURE=2.

def discriminative_targets(rows,vectors,np,dim=768):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list)
    for i,r in enumerate(rows):by[r["word"]].append(i)
    folds=[fold(r) for r in rows]
    targets={};correct=0
    for f in range(5):
        fitting={group_key(r) for i,r in enumerate(rows) if folds[i]!=f}
        held={group_key(r) for i,r in enumerate(rows) if folds[i]==f}
        if fitting&held:raise ValueError("Teacher fold leakage")
        for word,indices in by.items():
            train=[i for i in indices if folds[i]!=f]
            dev=[i for i in indices if folds[i]==f and i in vectors]
            labels=[rows[i]["gold"] for i in train]
            if not dev or len(set(labels))<2:continue
            a,b=centered_vectors(train,dev,vectors,vectors,np,dim)
            v=DictVectorizer(sparse=True)
            x=v.fit_transform([vector(word,rows[i]["text"]) for i in train])
            z=v.transform([vector(word,rows[i]["text"]) for i in dev])
            x=hstack([x,csr_matrix(a*CONTEXT_SCALE)],format="csr")
            z=hstack([z,csr_matrix(b*CONTEXT_SCALE)],format="csr")
            clf=LogisticRegression(C=C,max_iter=400,solver="lbfgs",random_state=0).fit(x,labels)
            logp=clf.predict_log_proba(z)
            for j,i in enumerate(dev):
                if not b[j,-1]:continue
                scores=logp[j]/TEMPERATURE
                probs=np.exp(scores-np.max(scores));probs/=probs.sum()
                if not np.isfinite(probs).all():raise ValueError("Invalid teacher probability")
                targets[i]={str(s):float(p) for s,p in zip(clf.classes_,probs)}
                correct+=int(str(clf.classes_[int(np.argmax(probs))])==rows[i]["gold"])
    return targets,correct

def compare(train,dev,table,tv,np,dim):
    old,old_correct=crossfit(train,tv,np)
    new,new_correct=discriminative_targets(train,tv,np,dim)
    shared=sorted(set(old)&set(new))
    if not shared:raise ValueError("No common teacher coverage")
    def accuracy(targets,ids):
        return sum(max(targets[i],key=targets[i].get)==train[i]["gold"] for i in ids)/len(ids)
    def keyed(targets):
        return {(train[i]["word"],train[i]["text"]):targets[i] for i in shared}
    # Identical distillation coverage, input table and student architecture.
    # Students may still use all supervised examples in both configurations.
    results={}
    for name,targets in (("prototype",old),("discriminative",new)):
        results[name]=experiment(train,dev,table,np,targets=keyed(targets))
    return {"teacher":{"prototypeTargets":len(old),"discriminativeTargets":len(new),
                       "prototypeAccuracy":old_correct/len(old),"discriminativeAccuracy":new_correct/len(new),
                       "matchedTargets":len(shared),"matchedPrototypeAccuracy":accuracy(old,shared),
                       "matchedDiscriminativeAccuracy":accuracy(new,shared),
                       "temperature":TEMPERATURE,"contextScale":CONTEXT_SCALE,"C":C},
            "students":results}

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
    chars=vocabulary(train,tokenizer)
    table,q,scale=build_table(chars,tokenizer,encoder.get_input_embeddings().weight.detach().numpy(),np)
    tv,skips=encode(train,tokenizer,encoder,torch,np)
    dim=encoder.config.hidden_size
    del encoder
    report={"format":"athenaeum-cwn-contextual-distillation-research","schema":1,"model":MODEL,"revision":REVISION,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"train":len(train),"development":len(dev),
            "encodedTrain":len(tv),"skips":skips,**compare(train,dev,table,tv,np,dim),
            "limitations":["Five sentence-group folds; teacher never fits its held group",
                           "Teacher inference only on training contexts; student receives no contextual transformer at inference",
                           "Matched coverage compares teacher architectures and their chosen temperature together",
                           "Fixed static student architecture; no additional dictionary examples in this ablation",
                           "Development results only; no export, mapping or production assertions"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_CONTEXTUAL_DISTILLATION "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

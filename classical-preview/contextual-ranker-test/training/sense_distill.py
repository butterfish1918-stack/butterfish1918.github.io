"""v52: cross-fitted contextual teacher targets for a sparse, encoder-free student."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
from sense_learn import read_groups, split_rows, group_key, fit, rank
from sense_discriminative import vector
from sense_encoder import MODEL, REVISION, encode

def fold(row):
    return int(hashlib.sha256(("distill-v52:"+group_key(row)).encode()).hexdigest()[:16],16)%5

def prototypes(rows,vectors,indices,np):
    grouped=collections.defaultdict(list)
    for i in indices:
        if i in vectors:grouped[rows[i]["word"]].append((rows[i]["gold"],vectors[i]))
    result={}
    for word,items in grouped.items():
        mean=np.mean([x for _,x in items],axis=0)
        by=collections.defaultdict(list)
        for sid,x in items:
            z=x-mean;n=np.linalg.norm(z)
            if n>1e-8:by[sid].append(z/n)
        profiles={}
        for sid,vs in by.items():
            p=np.mean(vs,axis=0);n=np.linalg.norm(p)
            if n>1e-8:profiles[sid]=(p/n,len(vs))
        result[word]=(mean,profiles)
    return result

def teacher_scores(row,x,model,profiles,np):
    base=rank(model,row["word"],row["text"],.5)
    mean,ps=profiles.get(row["word"],(None,{}))
    z=None
    if x is not None and mean is not None:
        z=x-mean;n=np.linalg.norm(z)
        z=z/n if n>1e-8 else None
    out={}
    for sid,score,_ in base:
        if z is not None and sid in ps:
            p,n=ps[sid];score+=16*float(np.dot(z,p))*n/(n+3)
        out[sid]=score
    return out

def soft_targets(scores,temperature=4):
    if not scores:return {}
    peak=max(scores.values())
    weights={k:math.exp((v-peak)/temperature) for k,v in scores.items()}
    total=sum(weights.values())
    return {k:v/total for k,v in weights.items()}

def crossfit(rows,vectors,np):
    targets={};correct=0
    for f in range(5):
        train=[i for i,r in enumerate(rows) if fold(r)!=f]
        held=[i for i,r in enumerate(rows) if fold(r)==f]
        assert not {group_key(rows[i]) for i in train}&{group_key(rows[i]) for i in held}
        model=fit([rows[i] for i in train])
        ps=prototypes(rows,vectors,train,np)
        for i in held:
            scores=teacher_scores(rows[i],vectors.get(i),model,ps,np)
            if i not in vectors or len(scores)<2:continue
            targets[i]=soft_targets(scores)
            correct+=max(scores,key=scores.get)==rows[i]["gold"]
    return targets,correct

def students(train,dev,targets,np,compress=False):
    if compress:
        from sense_compress import new_stats,add_constant,add_word,finalize
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    train_by=collections.defaultdict(list);dev_by=collections.defaultdict(list)
    for i,r in enumerate(train):train_by[r["word"]].append(i)
    for i,r in enumerate(dev):dev_by[r["word"]].append(i)
    stats=[{"teacherMix":a,"correct":0,"covered":0,"parameterBytes":0,"featureCount":0,
            "gates":{str(m):{"asserted":0,"correct":0} for m in (0,.1,.2,.4,.6,.8,.9)}} for a in (0,.25,.5)]
    if compress:
        for out in stats:out["compression"]=new_stats()
    for word,indices in train_by.items():
        eval_ids=dev_by.get(word,[])
        if not eval_ids:continue
        labels=[train[i]["gold"] for i in indices];classes=sorted(set(labels))
        v=DictVectorizer(sparse=True)
        x=v.fit_transform([vector(word,train[i]["text"]) for i in indices])
        z=v.transform([vector(word,dev[i]["text"]) for i in eval_ids])
        for out in stats:
            mix=out["teacherMix"]
            if len(classes)==1:
                out["covered"]+=len(eval_ids);out["correct"]+=sum(dev[i]["gold"]==classes[0] for i in eval_ids)
                if compress:add_constant(out["compression"],word,classes[0],[dev[i] for i in eval_ids])
                continue
            src=[];ys=[];weights=[]
            for j,i in enumerate(indices):
                # Teacher distribution is cross-fitted; no target's gold label used by teacher.
                target=targets.get(i,{})
                if not target or mix==0:
                    src.append(j);ys.append(labels[j]);weights.append(1.)
                    continue
                for sid in classes:
                    w=mix*target.get(sid,0)+(1-mix)*int(sid==labels[j])
                    if w>1e-8:src.append(j);ys.append(sid);weights.append(w)
            clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0)
            clf.fit(x[src],ys,sample_weight=weights)
            # Size estimate for float32 linear parameters only, excluding vocabulary/runtime.
            out["parameterBytes"]+=4*(clf.coef_.size+clf.intercept_.size)
            out["featureCount"]+=len(v.vocabulary_)
            probs=clf.predict_proba(z)
            if compress:add_word(out["compression"],word,v,clf,z,[dev[i] for i in eval_ids],probs,np)
            for j,i in enumerate(eval_ids):
                order=np.argsort(-probs[j],kind="stable")
                best,second=order[:2]
                ok=str(clf.classes_[best])==dev[i]["gold"]
                out["covered"]+=1;out["correct"]+=ok
                if z[j].nnz==0:continue
                margin=float(probs[j,best]-probs[j,second])
                for m,g in out["gates"].items():
                    if margin>=float(m):g["asserted"]+=1;g["correct"]+=ok
    for out in stats:
        if compress:finalize(out["compression"],len(dev))
        out["accuracy"]=out["correct"]/len(dev)
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return stats

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);p.add_argument("--compress",action="store_true");a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    tv,skips=encode(train,tokenizer,encoder,torch,np)
    if not tv:raise ValueError("No training embeddings")
    targets,correct=crossfit(train,tv,np)
    if not targets:raise ValueError("No cross-fitted teacher targets")
    del encoder
    report={"format":"athenaeum-cwn-distillation-research","schema":1,"sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"teacher":MODEL,"revision":REVISION,"train":len(train),"development":len(dev),"encodedTrain":len(tv),"trainSkips":skips,"crossFittedTargets":len(targets),"crossFittedTeacherAccuracy":correct/len(targets),"students":students(train,dev,targets,np,compress=a.compress),"limitations":["Development only; official test untouched; exact normalized sentence grouping","Teacher only encodes training rows; student prediction requires neither encoder nor network","No new semantic supervision beyond training examples; transfer may be limited","Parameter bytes exclude vocabulary, serialization and runtime; no export or deployment"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_DISTILLATION "+json.dumps(report,ensure_ascii=False))

if __name__=="__main__":main()

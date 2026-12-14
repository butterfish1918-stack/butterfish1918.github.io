"""v85: grouped nested learning curves and sense-support error audit."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,group_key
from sense_discriminative import vector

FRACTIONS=(.2,.4,.6,.8,1.)
BUCKETS=("unseen-headword","unseen-sense","1-4","5-19","20-99","100+")

def group_order(rows):
    groups=collections.defaultdict(list)
    for r in rows:groups[group_key(r)].append(r)
    return [groups[k] for k in sorted(groups,key=lambda k:(hashlib.sha256(("v85-learning:"+k).encode()).hexdigest(),k))]

def subset(groups,fraction):
    if not 0<fraction<=1:raise ValueError("Invalid training fraction")
    n=max(1,int(len(groups)*fraction)) if groups else 0
    return [r for g in groups[:n] for r in g]

def support_bucket(counts,word,gold):
    if word not in counts:return "unseen-headword"
    n=counts[word].get(gold,0)
    return "unseen-sense" if n==0 else "1-4" if n<5 else "5-19" if n<20 else "20-99" if n<100 else "100+"

def sense_weights(labels,exponent,cap,np):
    if not 0<=exponent<=1 or cap<1:raise ValueError("Invalid sense weighting")
    counts=collections.Counter(labels)
    if not labels:return np.array([],dtype=np.float64)
    # Normalize by the per-headword mean count; cap extreme upweighting and
    # preserve total sample mass, so regularization is comparable across variants.
    mean=len(labels)/len(counts)
    weights=np.array([min(cap,(mean/counts[g])**exponent) for g in labels],dtype=np.float64)
    return weights/weights.mean()

def evaluate(train,dev,exponent=0.,cap=4.):
    import numpy as np
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    counts={}
    for r in train:
        by[r["word"]].append(r)
        counts.setdefault(r["word"],collections.Counter())[r["gold"]]+=1
    for i,r in enumerate(dev):ev[r["word"]].append((i,r))
    predictions={}
    for word,examples in ev.items():
        rows=by.get(word,[])
        if not rows:continue
        labels=[r["gold"] for r in rows]
        if len(set(labels))==1:
            for i,_ in examples:predictions[i]=labels[0]
            continue
        v=DictVectorizer(sparse=True)
        x=v.fit_transform([vector(word,r["text"]) for r in rows])
        z=v.transform([vector(word,r["text"]) for _,r in examples])
        if not x.shape[1]:continue
        clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0).fit(x,labels,sample_weight=sense_weights(labels,exponent,cap,np))
        for (i,_),p in zip(examples,clf.predict(z)):predictions[i]=str(p)
    strata={k:{"n":0,"correct":0} for k in BUCKETS}
    words=collections.defaultdict(lambda:{"n":0,"correct":0,"unseenGold":0,"train":0,"senses":0})
    for i,r in enumerate(dev):
        word,gold=r["word"],r["gold"]
        bucket=support_bucket(counts,word,gold)
        ok=predictions.get(i)==gold
        s=strata[bucket];s["n"]+=1;s["correct"]+=int(ok)
        w=words[word];w["n"]+=1;w["correct"]+=int(ok)
        w["unseenGold"]+=int(bucket in BUCKETS[:2])
        w["train"]=len(by.get(word,[]));w["senses"]=len(counts.get(word,{}))
    missing=sum(strata[k]["n"] for k in BUCKETS[:2])
    correct=sum(s["correct"] for s in strata.values())
    for s in strata.values():
        s["accuracy"]=s["correct"]/s["n"] if s["n"] else None
        s["errors"]=s["n"]-s["correct"]
    # Oracle ceiling only for classifiers restricted to observed training sense IDs.
    return {"train":len(train),"trainGroups":len({group_key(r) for r in train}),
            "development":len(dev),"correct":correct,"covered":len(predictions),"weightExponent":exponent,"weightCap":cap,
            "accuracy":correct/len(dev),"unseenGold":missing,"inventoryCeiling":1-missing/len(dev),
            "seenSenseAccuracy":correct/(len(dev)-missing) if missing<len(dev) else None,
            "strata":strata,"perWord":[{"word":w,**s} for w,s in sorted(words.items())]}

def run(rows):
    train,dev=split_rows(rows)
    groups=group_order(train)
    held={group_key(r) for r in dev}
    if not train or not dev:raise ValueError("Empty partition")
    results=[]
    for f in FRACTIONS:
        chosen=subset(groups,f)
        if {group_key(r) for r in chosen}&held:raise ValueError("Group leakage")
        result=evaluate(chosen,dev);result["fraction"]=f;results.append(result)
    full=results[-1]
    need=max(0,int(__import__("math").ceil(.95*len(dev)))-full["correct"])
    return {"format":"athenaeum-cwn-learning-curve-research","schema":1,"train":len(train),"development":len(dev),
            "results":results,"fullTrainingAdditionalCorrectFor95":need,
            "limitations":["Nested deterministic sentence-group subsets; no new corpus ingestion",
                           "Lexical classifier only; this curve is not the contextual encoder's learning curve",
                           "Support strata are defined using gold labels for error analysis only, never inference",
                           "Inventory ceiling assumes only training-observed IDs, not an absolute language-model limit",
                           "Repeated development evaluation; no independent test or production assertions"]}

def main():
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,_=read_groups(a.train);report=run(rows)
    report["sourceSha256"]=hashlib.sha256(Path(a.train).read_bytes()).hexdigest()
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_LEARNING_CURVE "+json.dumps(report,ensure_ascii=False),flush=True)

if __name__=="__main__":main()

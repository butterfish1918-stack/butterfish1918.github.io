"""v86: candidate-side dictionary example supervision, screened against all corpus contexts."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,group_key,signature,occurrence,features
from sense_gloss import inventory
from sense_discriminative import vector

def expand_examples(entries,rows,canon):
    denied={canon(group_key(r)) for r in rows}
    groups=collections.defaultdict(list);rejected=collections.Counter()
    for word,senses in sorted(entries.items()):
        for sid,profile in sorted(senses.items()):
            for text in sorted(profile["examples"]):
                key=canon(group_key({"text":text}))
                if not key or occurrence(word,text) is None or not features(word,text):
                    rejected["invalid"]+=1;continue
                if key in denied:
                    rejected["corpusOverlap"]+=1;continue
                groups[(canon(word),key)].append((word,sid,text))
    extra=[]
    for group in groups.values():
        # A normalized context with contradictory labels is not reliable supervision.
        if len({sid for _,sid,_ in group})!=1:
            rejected["ambiguous"]+=len(group);continue
        # Preserve original spelling for each available headword.
        by=collections.defaultdict(list)
        for word,sid,text in group:by[word].append((sid,text))
        for word,items in sorted(by.items()):
            sid,text=min(items)
            extra.append({"word":word,"text":text,"gold":sid})
            rejected["duplicate"]+=len(items)-1
    assert not denied&{canon(group_key(r)) for r in extra}
    return extra,dict(rejected)

def combined_weights(labels,original_count,example_weight,exponent,np,cap=4.):
    if not 0<=original_count<=len(labels) or not 0<example_weight<=1 or not 0<=exponent<=1 or cap<1:
        raise ValueError("Invalid weighting configuration")
    mass=np.array([1.]*original_count+[example_weight]*(len(labels)-original_count),dtype=np.float64)
    if not labels or exponent==0:return mass
    counts=collections.defaultdict(float)
    for label,w in zip(labels,mass):counts[label]+=float(w)
    mean=float(mass.sum())/len(counts)
    weights=mass*np.array([min(cap,(mean/counts[label])**exponent) for label in labels])
    return weights*(mass.sum()/weights.sum())

def experiment(train,dev,extra,balanced=False):
    import numpy as np
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list);ev=collections.defaultdict(list);add=collections.defaultdict(list)
    for r in train:by[r["word"]].append(r)
    for r in dev:ev[r["word"]].append(r)
    for r in extra:add[r["word"]].append(r)
    variants=[("control",0.,0.),("rare",.25,0.),("rare",1.,0.),("all",.25,0.),("all",1.,0.)]
    if balanced:variants.extend([("control",0.,1.),("all",.25,.5),("all",.25,1.),("all",1.,.5),("all",1.,1.)])
    results=[{"scope":scope,"exampleWeight":weight,"balanceExponent":exponent,"correct":0,"covered":0,
              "addedRows":0,"originalUnseenGold":0,"unseenGoldAfterExpansion":0,
              "originalUnseenCorrect":0,"rareCorrect":0,"rareN":0,"perWord":[]}
             for scope,weight,exponent in variants]
    for word,examples in sorted(ev.items()):
        original=by.get(word,[]);counts=collections.Counter(r["gold"] for r in original)
        for out in results:
            scope,weight=out["scope"],out["exampleWeight"]
            augmented=[r for r in add.get(word,[]) if scope=="all" or (scope=="rare" and counts[r["gold"]]<5)]
            rows=original+augmented;labels=[r["gold"] for r in rows];classes=set(labels)
            out["addedRows"]+=len(augmented)
            predictions=[None]*len(examples)
            if len(classes)==1:predictions=[labels[0]]*len(examples)
            elif len(classes)>1:
                v=DictVectorizer(sparse=True)
                x=v.fit_transform([vector(word,r["text"]) for r in rows])
                z=v.transform([vector(word,r["text"]) for r in examples])
                if x.shape[1]:
                    weights=combined_weights(labels,len(original),weight if augmented else 1.,out["balanceExponent"],np)
                    clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0).fit(x,labels,sample_weight=weights)
                    predictions=clf.predict(z)
            correct=0
            for r,p in zip(examples,predictions):
                g=r["gold"];ok=p==g;correct+=int(ok)
                out["covered"]+=int(p is not None)
                out["originalUnseenGold"]+=int(g not in counts)
                out["unseenGoldAfterExpansion"]+=int(g not in classes)
                out["originalUnseenCorrect"]+=int(g not in counts and ok)
                out["rareN"]+=int(counts[g]<5)
                out["rareCorrect"]+=int(counts[g]<5 and ok)
            out["correct"]+=correct
            out["perWord"].append({"word":word,"n":len(examples),"correct":correct,"added":len(augmented)})
    for out in results:
        out["accuracy"]=out["correct"]/len(dev)
        out["rareAccuracy"]=out["rareCorrect"]/out["rareN"] if out["rareN"] else None
        out["inventoryCeiling"]=1-out["unseenGoldAfterExpansion"]/len(dev)
        out["macroWordAccuracy"]=sum(w["correct"]/w["n"] for w in out["perWord"])/len(out["perWord"])
    return results

def main():
    from opencc import OpenCC
    from functools import lru_cache
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);p.add_argument("--balanced",action="store_true");a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    convert=lru_cache(maxsize=32768)(OpenCC("t2s").convert)
    def canon(s):return signature("".join(convert(c) for c in s))
    profiles,excluded=inventory(a.train,{group_key(r) for r in rows})
    extra,rejected=expand_examples(profiles,rows,canon)
    known={(r["word"],r["gold"]) for r in train}
    report={"format":"athenaeum-cwn-dictionary-example-expansion","schema":1,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),
            "train":len(train),"development":len(dev),"exactCandidateExamplesExcluded":excluded,
            "extraExamples":len(extra),"extraHeadwords":len({r["word"] for r in extra}),
            "extraSensePairs":len({(r["word"],r["gold"]) for r in extra}),
            "newSensePairs":len({(r["word"],r["gold"]) for r in extra}-known),
            "rejected":rejected,"results":experiment(train,dev,extra,balanced=a.balanced),
            "limitations":["Frequency balancing uses effective weighted sense counts and preserves total training mass within each configuration","Candidate-side dictionary examples from same CWN source, not a new independent corpus",
                           "No test-sense labels, gold POS or definitions used as prediction inputs",
                           "Exact normalized overlap removed against all accepted corpus contexts, including development; near duplicates not ruled out",
                           "Candidate inventory may contain senses absent from supervised training; dictionary examples are weak supervision",
                           "Development comparison only; no mapping to installed dictionary or distribution of learned data"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_EXAMPLE_EXPANSION "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

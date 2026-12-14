"""v88: cross-inventory definition matching without equating sense identifiers."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
from functools import lru_cache
from sense_learn import read_groups,split_rows,group_key,signature,occurrence,rank,fit
from sense_gloss import grams,inventory
from micls_learn import read_micls

@lru_cache(maxsize=65536)
def gramset(text):return frozenset(grams(text))

def cosine(a,b):
    return len(a&b)/math.sqrt(len(a)*len(b)) if a and b else 0.

def pair_vector(row,definitions,canon):
    left,right=occurrence(row["word"],row["text"])
    left,right=canon(left[-24:]),canon(right[:24])
    word=canon(row["word"])
    contexts=[gramset(left+" "+right)-{word},gramset(left)-{word},gramset(right)-{word},
              gramset(left[-6:]+" "+right[:6])-{word}]
    values=[]
    for d in definitions:
        text=canon(d);g=gramset(text)-{word}
        values.append([*(cosine(q,g) for q in contexts),math.log1p(len(contexts[0]&g)),
                       math.log1p(len(g)),float(bool(text) and text in left+right)])
    return [max(v[k] for v in values) for k in range(7)] if values else [0.]*7

def cwn_profiles(entries):
    return {w:{sid:tuple(sorted(p["definitions"])) for sid,p in senses.items() if p["definitions"]}
            for w,senses in entries.items()}

def micls_profiles(profiles):
    out=collections.defaultdict(dict)
    for sid,p in profiles.items():out[p["word"]][sid]=(p["definition"],)
    return dict(out)

def screen_transfer(rows,denied,canon):
    return [r for r in rows if canon(group_key(r)) not in denied]

def training_pairs(rows,profiles,canon):
    xs=[];ys=[];weights=[];groups=0;skips=0
    for r in rows:
        # All available headword profiles, not a row-specific supplied candidate list.
        p=profiles.get(r["word"],{})
        if r["gold"] not in p or len(p)<2:skips+=1;continue
        groups+=1
        for sid,defs in sorted(p.items()):
            yes=sid==r["gold"]
            xs.append(pair_vector(r,defs,canon));ys.append(int(yes))
            weights.append(.5 if yes else .5/(len(p)-1))
    return xs,ys,weights,groups,skips

def evaluate(train,dev,profiles,external,external_profiles,canon):
    import numpy as np
    from sklearn.linear_model import LogisticRegression
    a,ay,aw,ag,askip=training_pairs(train,profiles,canon)
    b,by,bw,bg,bskip=training_pairs(external,external_profiles,canon)
    if not a or not b:raise ValueError("Empty supervised pair set")
    # Give each corpus equal total weight in pooled fit, while retaining the
    # CWN control's total sample mass for a matched regularization comparison.
    scale=.5*sum(aw)/sum(bw)
    models={}
    for name,x,y,w in (("cwn",a,ay,aw),("micls",b,by,[v*2*scale for v in bw]),
                       ("pooled",a+b,ay+by,[.5*v for v in aw]+[scale*v for v in bw])):
        models[name]=LogisticRegression(C=1.,max_iter=300,solver="lbfgs",random_state=0).fit(np.asarray(x),y,sample_weight=w)
    del a,b,ay,by,aw,bw
    freq=collections.Counter((r["word"],r["gold"]) for r in train)
    lexical=fit(train)
    variants=["lexical-control","frequency","cwn","micls","pooled","cwn+lexical","micls+lexical","pooled+lexical"]
    stats={k:{"correct":0,"rareCorrect":0,"unseenCorrect":0,"covered":0} for k in variants}
    rare=unseen=missing=0
    for r in dev:
        w,g=r["word"],r["gold"];support=freq[w,g]
        rare+=support<20;unseen+=support==0
        base=rank(lexical,w,r["text"],.5)
        p=profiles.get(w,{})
        missing+=g not in p
        def add(name,sid):
            if sid is None:return
            s=stats[name];ok=sid==g;s["covered"]+=1;s["correct"]+=ok
            s["rareCorrect"]+=ok and support<20;s["unseenCorrect"]+=ok and support==0
        add("lexical-control",base[0][0] if base else None)
        if not p:continue
        ids=sorted(p);x=np.asarray([pair_vector(r,p[s],canon) for s in ids])
        prior=[math.log1p(freq[w,s]) for s in ids]
        # Fixed floor for senses not observed in the lexical training inventory.
        base_scores={s:v for s,v,_ in base}
        floor=min(base_scores.values(),default=0.)-1.
        lex=[base_scores.get(s,floor) for s in ids]
        def best(scores):return ids[min(range(len(ids)),key=lambda i:(-scores[i],ids[i]))]
        add("frequency",best(prior))
        for name,clf in models.items():
            logits=clf.decision_function(x)
            add(name,best(logits))
            add(name+"+lexical",best(logits+np.asarray(lex)))
    for s in stats.values():
        s["accuracy"]=s["correct"]/len(dev)
        s["rareAccuracy"]=s["rareCorrect"]/rare if rare else None
        s["unseenAccuracy"]=s["unseenCorrect"]/unseen if unseen else None
    return {"cwnTrainingGroups":ag,"miclsTrainingGroups":bg,"cwnSkipped":askip,"miclsSkipped":bskip,
            "rareDevelopment":rare,"unseenDevelopment":unseen,"missingCandidateGold":missing,"results":stats}

def main():
    from opencc import OpenCC
    p=argparse.ArgumentParser()
    for k in ("cwn","micls","report"):p.add_argument("--"+k,required=True)
    a=p.parse_args()
    rows,_=read_groups(a.cwn);train,dev=split_rows(rows)
    mr,_,mp=read_micls(a.micls,include_profiles=True);mt,_=split_rows(mr)
    convert=lru_cache(maxsize=32768)(OpenCC("t2s").convert)
    @lru_cache(maxsize=65536)
    def canon(s):return signature("".join(convert(c) for c in s))
    denied={canon(group_key(r)) for r in dev}
    # Screen both fitting sources against normalized CWN development contexts.
    ct=screen_transfer(train,denied,canon);external=screen_transfer(mt,denied,canon)
    # Bound CPU and memory deterministically; the full MiCLS source remains available.
    external=sorted(external,key=lambda r:hashlib.sha256(("v88:"+r["word"]+"\0"+group_key(r)).encode()).hexdigest())[:12000]
    entries,_=inventory(a.cwn,{group_key(r) for r in rows})
    result=evaluate(ct,dev,cwn_profiles(entries),external,micls_profiles(mp),canon)
    report={"format":"athenaeum-cross-inventory-definition-transfer","schema":1,
            "sourceHashes":{k:hashlib.sha256(Path(getattr(a,k)).read_bytes()).hexdigest() for k in ("cwn","micls")},
            "cwnTrain":len(ct),"development":len(dev),"miclsTrain":len(external),"cwnExcluded":len(train)-len(ct),
            "miclsOverlapExcluded":len(mt)-len(screen_transfer(mt,denied,canon)),**result,
            "limitations":["Separate IDs, no cross-dictionary semantic equivalence assumed",
                           "Candidate-side definitions used; full available headword inventory rather than row-specific candidate subsets",
                           "Only normalized exact sentence overlap screened; near duplicates and original-source overlap not ruled out",
                           "MiCLS training subset bounded to 12000; no official test partitions used",
                           "Development comparison, not independent test, no production deployment"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_CROSS_INVENTORY "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

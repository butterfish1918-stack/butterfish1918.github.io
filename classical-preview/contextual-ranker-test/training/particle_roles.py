"""v66: corpus-supervised particle-role diagnostics, not construction labels."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
from sense_learn import signature
from sense_discriminative import vector

# These are UD annotation targets, not Athenaeum construction IDs.
TARGETS=set("了 把 被 的 得 过 再 因为 所以".split())

def read_rows(path):
    rows=[]
    for block in Path(path).read_text(encoding="utf-8").strip().split("\n\n"):
        tokens=[f for l in block.splitlines() if (f:=l.split("\t"))[0].isdigit() and len(f)==10]
        if not tokens:continue
        forms=[f[1] for f in tokens];text="".join(forms);key=signature(text)
        if not key or "<" in text or ">" in text:continue
        for i,f in enumerate(tokens):
            word=f[1]
            if word not in TARGETS or f[3]=="_" or f[7]=="_":continue
            marked="".join(forms[:i])+"<"+word+">"+"".join(forms[i+1:])
            rows.append({"word":word,"text":marked,"group":key,"label":f[3]+":"+f[7]})
    return rows

def experiment(train,dev):
    import numpy as np
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    for r in train:by[r["word"]].append(r)
    for r in dev:ev[r["word"]].append(r)
    per=[]
    for word,examples in sorted(ev.items()):
        rows=by[word];counts=collections.Counter(r["label"] for r in rows)
        labels=collections.Counter(r["label"] for r in examples)
        guesses={name:[] for name in ("majority","lexical","balanced")}
        if not rows:
            for name in guesses:guesses[name]=[None]*len(examples)
        else:
            majority=min(counts,key=lambda k:(-counts[k],k))
            guesses["majority"]=[majority]*len(examples)
            if len(counts)==1:
                guesses["lexical"]=guesses["majority"][:]
                guesses["balanced"]=guesses["majority"][:]
            else:
                v=DictVectorizer(sparse=True)
                x=v.fit_transform([vector(word,r["text"]) for r in rows])
                z=v.transform([vector(word,r["text"]) for r in examples])
                y=[r["label"] for r in rows]
                for name,balance in (("lexical",None),("balanced","balanced")):
                    model=LogisticRegression(C=2.,class_weight=balance,max_iter=400,random_state=0).fit(x,y)
                    guesses[name]=model.predict(z).tolist()
        results={}
        for name,pred in guesses.items():
            by_label={label:{"n":n,"correct":sum(p==label and r["label"]==label for p,r in zip(pred,examples))} for label,n in sorted(labels.items())}
            results[name]={"correct":sum(p==r["label"] for p,r in zip(pred,examples)),"macroRoleRecall":sum(v["correct"]/v["n"] for v in by_label.values())/len(by_label),"roles":by_label}
        per.append({"word":word,"train":len(rows),"dev":len(examples),"trainRoles":dict(counts),"devRoles":dict(labels),"unseenRole":sum(n for k,n in labels.items() if k not in counts),"results":results})
    n=len(dev)
    return {"n":n,"words":per,"microAccuracy":{name:sum(w["results"][name]["correct"] for w in per)/n for name in ("majority","lexical","balanced")},"macroHeadwordAccuracy":{name:sum(w["results"][name]["correct"]/w["dev"] for w in per)/len(per) for name in ("majority","lexical","balanced")}}

def main():
    p=argparse.ArgumentParser()
    for k in ("train","dev","report"):p.add_argument("--"+k,required=True)
    a=p.parse_args();train=read_rows(a.train);dev=read_rows(a.dev)
    reserved={r["group"] for r in dev}
    filtered=[r for r in train if r["group"] not in reserved]
    if not filtered or not dev:raise ValueError("Empty corpus")
    report={"format":"athenaeum-particle-role-research","schema":1,"sourceHashes":{k:hashlib.sha256(Path(getattr(a,k)).read_bytes()).hexdigest() for k in ("train","dev")},"trainingOccurrences":len(filtered),"overlapExcluded":len(train)-len(filtered),"evaluation":experiment(filtered,dev),"limitations":["Gold target boundaries supplied; context features use raw neighboring characters only, no gold POS or dependency at inference","UPOS and dependency relation at target are annotation proxies, not verified construction meanings","Because target words differ greatly in frequency, report per-role recall and macro headword accuracy; rare roles cannot establish reliability","Exact normalized sentence exclusion only; development split is not independent","No dictionary mapping or production activation"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("PARTICLE_ROLES "+json.dumps(report,ensure_ascii=False))
if __name__=="__main__":main()

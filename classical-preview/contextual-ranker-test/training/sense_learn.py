"""v42: train-only CWN sense classifier. Separate source inventory; no reader assertions."""
import argparse
import collections
import hashlib
import json
import math
import re
import unicodedata
from pathlib import Path

def signature(s):
    return "".join(c for c in unicodedata.normalize("NFKC",s) if not c.isspace() and unicodedata.category(c)[0] not in "PZ")

def occurrence(word,text):
    marker="<"+word+">"
    if text.count(marker)!=1:return None
    left,right=text.split(marker)
    if "<" in left+right or ">" in left+right:return None
    return left,right

def features(word,text):
    pair=occurrence(word,text)
    if pair is None:return set()
    out=set()
    for side,part in zip(("L","R"),pair):
        # Keep direction and position near the selected occurrence, and wider context.
        chars=part[-24:] if side=="L" else part[:24]
        local=chars[-5:] if side=="L" else chars[:5]
        for i,c in enumerate(reversed(local) if side=="L" else local,1):
            out.add(f"{side}{i}:{c}")
        for n in (1,2,3):
            for i in range(len(chars)-n+1):
                g=chars[i:i+n]
                if all(unicodedata.category(c).startswith("L") for c in g):
                    out.add(f"{side}:{g}")
    return out

def read_groups(path):
    import pyarrow.parquet as pq
    # NEVER use test_definition, test_pos, candidate examples or correct-sense fields as inputs.
    columns=["test_word","test_sentence","test_sense_id","cwn_sense_id","label"]
    groups={}
    count=0
    for batch in pq.ParquetFile(path).iter_batches(batch_size=8192,columns=columns):
        for r in batch.to_pylist():
            count+=1
            w,s,g,c,y=(r[k] for k in columns)
            if not all(isinstance(x,str) and x for x in (w,s,g,c)) or not isinstance(y,bool) or y!=(g==c):
                raise ValueError("Invalid flattened record")
            key=(w,s)
            group=groups.setdefault(key,{"word":w,"text":s,"gold":set(),"candidates":set()})
            group["candidates"].add(c)
            if y:group["gold"].add(c)
    rows=[];excluded=collections.Counter()
    for g in groups.values():
        if len(g["gold"])!=1 or not g["gold"]<=g["candidates"]:
            excluded["ambiguous_or_missing_gold"]+=1;continue
        if len(g["candidates"])<2 or not features(g["word"],g["text"]):
            excluded["unusable"]+=1;continue
        g["gold"]=next(iter(g["gold"]))
        rows.append(g)
    return rows,{"flattenedRows":count,"groups":len(groups),"excluded":dict(excluded)}

def group_key(r):
    # Split all target occurrences of the same normalized sentence together.
    return signature(r["text"].replace("<","").replace(">",""))

def split_rows(rows):
    train=[];dev=[]
    for r in rows:
        digest=hashlib.sha256(group_key(r).encode()).hexdigest()
        (dev if int(digest[:16],16)%5==0 else train).append(r)
    assert not {group_key(r) for r in train}&{group_key(r) for r in dev}
    return train,dev

def fit(rows):
    model={}
    for r in rows:
        word=model.setdefault(r["word"],{})
        sense=word.setdefault(r["gold"],{"n":0,"f":collections.Counter()})
        sense["n"]+=1;sense["f"].update(features(r["word"],r["text"]))
    return model

def rank(model,word,text,weight=1):
    senses=model.get(word,{})
    if not senses:return []
    fs=features(word,text);total=sum(s["n"] for s in senses.values())
    globalf=collections.Counter()
    for s in senses.values():globalf.update(s["f"])
    ranked=[]
    for sid,s in senses.items():
        score=math.log(s["n"]/total);matched=0
        for f in fs:
            if globalf[f]<2:continue
            prior=globalf[f]/total
            p=(s["f"][f]+8*prior)/(s["n"]+8)
            score+=weight*max(-2,min(2,math.log(p/prior)))
            matched+=s["f"][f]>=2
        ranked.append((sid,score,matched))
    return sorted(ranked,key=lambda x:(-x[1],x[0]))

def evaluate(model,rows,weight):
    correct=covered=unseen=0;perword=collections.defaultdict(lambda:[0,0])
    gates={str(m):{"asserted":0,"correct":0} for m in (0,1,2,4,8)}
    for r in rows:
        ranked=rank(model,r["word"],r["text"],weight)
        if r["gold"] not in model.get(r["word"],{}):unseen+=1
        perword[r["word"]][1]+=1
        if not ranked:continue
        covered+=1
        ok=ranked[0][0]==r["gold"];correct+=ok;perword[r["word"]][0]+=ok
        # Only compare learned candidates. A one-sense inventory is not a confident claim.
        if len(ranked)<2 or ranked[0][2]<1:continue
        margin=ranked[0][1]-ranked[1][1]
        for m,g in gates.items():
            if margin>=float(m):g["asserted"]+=1;g["correct"]+=ok
    for g in gates.values():
        g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
        g["coverage"]=g["asserted"]/len(rows)
    return {"weight":weight,"n":len(rows),"covered":covered,"correct":correct,"unseenGold":unseen,"accuracy":correct/len(rows),"macroWordAccuracy":sum(c/n for c,n in perword.values())/len(perword),"gates":gates}

def main():
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);p.add_argument("--discriminative",action="store_true");p.add_argument("--gloss",action="store_true");p.add_argument("--encoder",action="store_true");a=p.parse_args()
    rows,counts=read_groups(a.train)
    train,dev=split_rows(rows)
    if not train or not dev:raise ValueError("Empty split")
    model=fit(train)
    report={"format":"athenaeum-cwn-research","schema":1,"inventory":"CWN 2.0","language":"zh-TW","source":{"name":"lopentu/Chinese-Wordnet-SemCor","revision":"65d08163152c87d707feefaade195d71f751d9b1","license":"MIT as published; underlying source-text review pending","sha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest()},"counts":counts,"train":len(train),"development":len(dev),"words":len(model),"learnedSenses":sum(len(v) for v in model.values()),"experiments":[evaluate(model,dev,w) for w in (0,.25,.5,1)],"limitations":["Official test partition never loaded","Exact normalized sentence grouping only; near-duplicate and source-family screening remain incomplete","No gold POS or definition inputs; candidates learned from training only","CWN IDs are not installed dictionary IDs; no automatic mapping or release"]}
    if a.discriminative:
        from sense_discriminative import experiment
        report["discriminative"]=[experiment(train,dev,c,extended) for c,extended in ((.1,False),(1.,False),(4.,False),(1.,True))]
    if a.gloss:
        from sense_gloss import inventory,compile_inventory,experiment
        entries,rejected=inventory(a.train,{group_key(r) for r in dev})
        compiled=compile_inventory(entries)
        report["glossExperiment"]={"scope":"development only; candidate-side inventory from official train partition; exact normalized development example exclusion, not near-duplicate clearance","inventorySenses":sum(len(v) for v in entries.values()),"excludedExamples":rejected,"candidates":[experiment(model,dev,compiled,d,e,expand) for d,e,expand in ((0,0,False),(2,0,False),(0,4,False),(2,4,False),(4,8,False),(4,8,True))]}
    if a.encoder:
        from sense_encoder import run
        report["encoderExperiment"]=run(train,dev,model)
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_SENSE_EVALUATION "+json.dumps(report,ensure_ascii=False))

if __name__=="__main__":main()

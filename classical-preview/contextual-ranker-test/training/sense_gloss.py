"""v44: candidate gloss and example evidence, independent of correct-sense metadata."""
import collections
import math
import unicodedata
from sense_learn import group_key, features, rank, occurrence, signature

def inventory(path, excluded):
    import pyarrow.parquet as pq
    # Candidate-side fields only. Screen examples against all development contexts.
    fields=["test_word","cwn_sense_id","cwn_definition","cwn_sentence"]
    entries=collections.defaultdict(lambda:collections.defaultdict(lambda:{"definitions":set(),"examples":set()}))
    rejected=set()
    for batch in pq.ParquetFile(path).iter_batches(batch_size=8192,columns=fields):
        for r in batch.to_pylist():
            w,sid,d,ex=(r[k] for k in fields)
            if not all(isinstance(x,str) and x for x in (w,sid,d,ex)):continue
            e=entries[w][sid];e["definitions"].add(d)
            key=group_key({"text":ex})
            if key in excluded:
                rejected.add((w,sid,key));continue
            if occurrence(w,ex) is not None:e["examples"].add(ex)
    return entries,len(rejected)

def grams(s):
    s=unicodedata.normalize("NFKC",s)
    out=set()
    for n in (1,2,3):
        for i in range(len(s)-n+1):
            g=s[i:i+n]
            if all(unicodedata.category(c).startswith("L") for c in g):out.add(g)
    return out

def similarity(a,b,idf):
    if not a or not b:return 0.
    # Bounded weighted cosine over binary context features.
    def mass(x):return sum(idf.get(k,1.) for k in x)
    return mass(a&b)/math.sqrt(mass(a)*mass(b))

def compile_inventory(entries):
    result={}
    for word,senses in entries.items():
        profiles={}
        for sid,e in senses.items():
            d=set().union(*(grams(t) for t in e["definitions"]))-{word}
            examples=[features(word,t) for t in sorted(e["examples"])]
            profiles[sid]=(d,examples)
        docs=[d for d,_ in profiles.values()]
        df=collections.Counter(g for d in docs for g in d)
        idf={g:1+math.log((len(docs)+1)/(n+1)) for g,n in df.items()}
        result[word]=(profiles,idf)
    return result

def experiment(model,dev,compiled,definition_weight,example_weight,expand=False):
    n=len(dev);correct=0;unseen=0;rescued=0;unseen_correct=0;macro=collections.defaultdict(lambda:[0,0])
    gates={str(m):{"asserted":0,"correct":0} for m in (0,1,2,4,8)}
    for r in dev:
        w=r["word"];text=r["text"];gold=r["gold"];base=rank(model,w,text,.5)
        macro[w][1]+=1
        if not base:continue
        profiles,idf=compiled.get(w,({},{}))
        pair=occurrence(w,text)
        q=grams(" ".join(pair or []))-{w}
        f=features(w,text)
        scores={sid:(score,matched) for sid,score,matched in base}
        missing=gold not in scores;unseen+=missing
        if expand:
            floor=min(s for s,_ in scores.values())-1
            for sid in profiles:scores.setdefault(sid,(floor,0))
        output=[]
        for sid,(score,matched) in scores.items():
            d,ex=profiles.get(sid,(set(),[]))
            ds=similarity(q,d,idf)
            es=max((similarity(f,x,{}) for x in ex),default=0.)
            output.append((sid,score+definition_weight*ds+example_weight*es,matched,ds,es))
        output.sort(key=lambda x:(-x[1],x[0]))
        best=output[0];ok=best[0]==gold
        correct+=ok;macro[w][0]+=ok
        unseen_correct+=missing and ok
        rescued+=ok and base[0][0]!=gold
        if len(output)<2 or (best[2]<1 and best[3]==0 and best[4]==0):continue
        margin=best[1]-output[1][1]
        for m,g in gates.items():
            if margin>=float(m):g["asserted"]+=1;g["correct"]+=ok
    for g in gates.values():
        g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
        g["coverage"]=g["asserted"]/n
    return {"definitionWeight":definition_weight,"exampleWeight":example_weight,"expandInventory":expand,"n":n,"correct":correct,"accuracy":correct/n,"macroWordAccuracy":sum(c/t for c,t in macro.values())/len(macro),"unseenGold":unseen,"unseenCorrect":unseen_correct,"rescuedBaselineErrors":rescued,"gates":gates}

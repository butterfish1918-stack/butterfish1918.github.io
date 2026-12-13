"""v48: broader MiCLS semantic supervision, isolated inventory and development split."""
import argparse
import collections
import csv
import hashlib
import json
from pathlib import Path
from sense_learn import features, fit, evaluate, split_rows, group_key, signature

REVISION="dc4713c88a89d5c8c63d4ef104421047ffabb2b5"
COLUMNS=["word","context","definition","formation","morpheme1","morpheme2","label"]

def read_micls(path,include_profiles=False):
    profiles={}
    groups={}
    stats=collections.Counter()
    with open(path,encoding="utf-8-sig",newline="") as f:
        reader=csv.reader(f,delimiter="\t",quoting=csv.QUOTE_NONE)
        for i,row in enumerate(reader):
            if i==0 and row==COLUMNS:continue
            stats["rawRows"]+=1
            if len(row)!=7:raise ValueError("Unexpected MiCLS row width")
            word,context,definition,formation,m1,m2,label=row
            if label not in ("0","1"):raise ValueError("Unexpected label")
            marker="#"+word+"#"
            if not word or not definition or context.count(marker)!=1:
                stats["invalidOccurrenceOrDefinition"]+=1;continue
            left,right=context.split(marker)
            if "#" in left+right or "<" in left+right or ">" in left+right:
                stats["ambiguousMarker"]+=1;continue
            text=left+"<"+word+">"+right
            # IDs are scoped to this inventory and distinguish candidate morphology.
            # No assumption of equivalence with CWN or an English dictionary.
            key=json.dumps([word,definition,formation,m1,m2],ensure_ascii=False,separators=(",",":"))
            sid="micls:"+hashlib.sha256(key.encode()).hexdigest()
            if include_profiles:profiles[sid]={"word":word,"definition":definition,"formation":formation,"morpheme1":m1,"morpheme2":m2}
            g=groups.setdefault((word,text),{"word":word,"text":text,"candidates":set(),"gold":set(),"negative":set()})
            g["candidates"].add(sid)
            g["gold" if label=="1" else "negative"].add(sid)
    rows=[]
    for g in groups.values():
        if len(g["gold"])!=1 or g["gold"]&g["negative"]:
            stats["conflictingOrMissingGold"]+=1;continue
        if not features(g["word"],g["text"]):
            stats["emptyContext"]+=1;continue
        g["gold"]=next(iter(g["gold"]))
        g.pop("negative")
        rows.append(g)
    stats["groups"]=len(groups)
    stats["accepted"]=len(rows)
    stats["singleCandidateGroups"]=sum(len(r["candidates"])==1 for r in rows)
    return (rows,dict(stats),profiles) if include_profiles else (rows,dict(stats))

def main():
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,stats=read_micls(a.train)
    train,dev=split_rows(rows)
    if not train or not dev:raise ValueError("Empty split")
    model=fit(train)
    # Report actual ambiguity separately; do not inflate accuracy with monosemous words.
    ambiguous_words={r["word"] for r in rows if len(r["candidates"])>1}
    ambiguous=[r for r in dev if r["word"] in ambiguous_words and len(r["candidates"])>1]
    if not ambiguous:raise ValueError("No ambiguous development groups")
    report={"format":"athenaeum-micls-research","schema":1,"inventory":"MiCLS","source":{"name":"wyy209/MiCLS","revision":REVISION,"license":"MIT as published; original text and dictionary rights review pending","sha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest()},"counts":stats,"train":len(train),"development":len(dev),"words":len(model),"learnedSenses":sum(len(v) for v in model.values()),"ambiguousDevelopment":len(ambiguous),"ambiguousHeadwords":len(ambiguous_words),"experiments":[evaluate(model,ambiguous,w) for w in (0,.25,.5,1)],"limitations":["Only official training TSV loaded; internal split by normalized sentence","Monosemous examples excluded from ambiguous evaluation","No official validation, test or OOV examples loaded","Candidate morphology and definitions used only to identify labels, never supplied to statistical predictor","No cross-inventory mappings or production deployment"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("MICLS_EVALUATION "+json.dumps(report,ensure_ascii=False))

if __name__=="__main__":main()

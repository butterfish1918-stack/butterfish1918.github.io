"""v56: headword-level candidate audit only; never infer semantic equivalence."""
import argparse
import collections
import hashlib
import json
import unicodedata
from pathlib import Path
from sense_learn import read_groups,split_rows,fit

def norm(s):return unicodedata.normalize("NFKC",s).strip()
def audit(model,entries):
    index=collections.defaultdict(dict)
    ids=set()
    for e in entries:
        if e.get("kind")!="dictionary":continue
        sid=e["id"]
        if sid in ids:raise ValueError("Duplicate dictionary ID")
        ids.add(sid)
        for form in [e["term"],*str(e.get("aliases","")).split(";")]:
            key=norm(form)
            if key:index[key][sid]=e
    stats=collections.Counter()
    examples=[]
    for word,senses in sorted(model.items()):
        candidates=index.get(norm(word),{})
        n=len(candidates)
        stats["researchHeadwords"]+=1
        stats["researchSenses"]+=len(senses)
        stats["candidatePairs"]+=n*len(senses)
        stats["noHeadwordMatch" if not n else "singleDictionaryCandidate" if n==1 else "multipleDictionaryCandidates"]+=1
        if n:stats["researchSensesWithHeadwordCandidates"]+=len(senses)
        if n==1 and len(senses)>1:stats["manyResearchSensesOneDictionaryCandidate"]+=1
        if n>1 and len(senses)==1:stats["oneResearchSenseManyDictionaryCandidates"]+=1
        # Headword presence is not a translation or sense correspondence.
        examples.append({"headword":word,"researchSenseCount":len(senses),"dictionaryCandidateCount":n,"approvedMappings":0})
    return {"counts":dict(stats),"dictionaryEntries":len(ids),"headwords":examples,"approvedMappings":0}

def main():
    p=argparse.ArgumentParser()
    for key in ("train","dictionary","report"):p.add_argument("--"+key,required=True)
    a=p.parse_args()
    rows,_=read_groups(a.train);train,_=split_rows(rows)
    entries=json.loads(Path(a.dictionary).read_text(encoding="utf-8"))
    result=audit(fit(train),entries)
    result.update({"format":"athenaeum-sense-mapping-audit","schema":1,"sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"dictionarySha256":hashlib.sha256(Path(a.dictionary).read_bytes()).hexdigest(),"scope":"exact normalized headword and installed alias only; no semantic equivalence; no production mapping or assertion"})
    Path(a.report).write_text(json.dumps(result,ensure_ascii=False)+"\n",encoding="utf-8")
    print("SENSE_MAPPING_AUDIT "+json.dumps(result,ensure_ascii=False))
if __name__=="__main__":main()

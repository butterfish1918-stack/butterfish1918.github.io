"""v54: research-only additive sense sidecar, with deterministic quantization and parity fixtures."""
import argparse
import collections
import gzip
import hashlib
import json
import math
from pathlib import Path
from sense_learn import read_groups,split_rows,fit,rank

SCALE=4096
WEIGHT=.5

def compile_model(model,source_hash):
    words=[]
    for word,senses in sorted(model.items()):
        ids=sorted(senses)
        total=sum(s["n"] for s in senses.values())
        globalf=collections.Counter()
        for s in senses.values():globalf.update(s["f"])
        priors=[round(SCALE*math.log(senses[s]["n"]/total)) for s in ids]
        features=[]
        for f,count in sorted(globalf.items()):
            if count<2:continue
            p=count/total
            values=[]
            for sid in ids:
                s=senses[sid]
                ratio=(s["f"][f]+8*p)/(s["n"]+8)/p
                values.append(round(SCALE*WEIGHT*max(-2,min(2,math.log(ratio)))))
            if any(values):features.append([f,values])
        words.append({"word":word,"ids":ids,"prior":priors,"features":features})
    return {"format":"athenaeum-linear-sense-research","schema":1,"inventory":"CWN 2.0","scale":SCALE,"sourceSha256":source_hash,"words":words,"assertionsEnabled":False}

def main():
    p=argparse.ArgumentParser()
    for k in ("train","model","fixtures","report"):p.add_argument("--"+k,required=True)
    a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows);model=fit(train)
    sha=hashlib.sha256(Path(a.train).read_bytes()).hexdigest()
    sidecar=compile_model(model,sha)
    raw=json.dumps(sidecar,ensure_ascii=False,separators=(",",":")).encode()
    Path(a.model).write_bytes(raw)
    # Local transient fixtures only. Do not publish passages or learned weights.
    cases=[]
    for r in dev:
        result=rank(model,r["word"],r["text"],WEIGHT)
        cases.append({"word":r["word"],"text":r["text"],"gold":r["gold"],"reference":[[sid,score] for sid,score,_ in result]})
    Path(a.fixtures).write_text(json.dumps(cases,ensure_ascii=False),encoding="utf-8")
    report={"format":"athenaeum-sense-export-research","schema":1,"modelSha256":hashlib.sha256(raw).hexdigest(),"sourceSha256":sha,"words":len(sidecar["words"]),"senses":sum(len(w["ids"]) for w in sidecar["words"]),"featureRows":sum(len(w["features"]) for w in sidecar["words"]),"bytes":len(raw),"gzipBytes":len(gzip.compress(raw,mtime=0)),"development":len(cases),"limitations":["Statistical baseline only, not distilled or pretrained model","Research inventory IDs; no dictionary mapping or assertions","Weights and evaluation text remain transient in CI; report only uploaded"]}
    Path(a.report).write_text(json.dumps(report)+"\n")
    print("SENSE_EXPORT "+json.dumps(report),flush=True)
if __name__=="__main__":main()

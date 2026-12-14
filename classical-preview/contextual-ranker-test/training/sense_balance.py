"""v87: matched capped sense-frequency weighting ablation."""
import argparse
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows
from sense_learning_curve import evaluate
VARIANTS=((0.,4.),(.25,4.),(.5,4.),(1.,4.),(1.,8.))

def run(train,dev):
    results=[evaluate(train,dev,exponent=e,cap=c) for e,c in VARIANTS]
    baseline=results[0]
    for r in results:
        r["accuracyChange"]=r["accuracy"]-baseline["accuracy"]
        rare=("1-4","5-19")
        r["rareCorrect"]=sum(r["strata"][k]["correct"] for k in rare)
        r["rareN"]=sum(r["strata"][k]["n"] for k in rare)
        r["rareAccuracy"]=r["rareCorrect"]/r["rareN"] if r["rareN"] else None
        r["frequentCorrect"]=sum(r["strata"][k]["correct"] for k in ("20-99","100+"))
        r["macroWordAccuracy"]=sum(w["correct"]/w["n"] for w in r["perWord"])/len(r["perWord"])
    return results

def main():
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    report={"format":"athenaeum-cwn-sense-balance-research","schema":1,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),
            "train":len(train),"development":len(dev),"results":run(train,dev),
            "limitations":["Same lexical model, training data and regularization for all variants; total per-headword weight normalized",
                           "Cap applies before mean normalization, not to final absolute sample weight",
                           "Rare-sense support is gold-dependent analysis only; no inference-time gold metadata",
                           "No new senses or data added; unseen gold remains an error",
                           "Development comparison, not independent test or production calibration"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_SENSE_BALANCE "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

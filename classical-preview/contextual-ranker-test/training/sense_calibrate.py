"""v47: confidence gate selection, separate confirmation, no official test access."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
from sense_learn import read_groups, split_rows, group_key, fit, rank

TARGET=.95
COVERAGE=.90

def partition(rows):
    parts=[[],[],[]]
    for row in rows:
        h=hashlib.sha256(("cwn-confidence-v47:"+group_key(row)).encode()).hexdigest()
        bucket=int(h[:16],16)%10
        parts[0 if bucket<8 else 1 if bucket==8 else 2].append(row)
    keys=[{group_key(r) for r in p} for p in parts]
    if any(keys[i]&keys[j] for i,j in ((0,1),(0,2),(1,2))):
        raise ValueError("Calibration partition overlap")
    if not all(parts):raise ValueError("Empty calibration partition")
    return parts

def wilson_lower(correct,n,z=1.6448536269514722):
    if not n:return None
    if not 0<=correct<=n:raise ValueError("Invalid counts")
    p=correct/n
    return (p+z*z/(2*n)-z*math.sqrt(p*(1-p)/n+z*z/(4*n*n)))/(1+z*z/n)

def predictions(model,rows,weight):
    out=[]
    for row in rows:
        ranked=rank(model,row["word"],row["text"],weight)
        if not ranked:
            out.append({"word":row["word"],"correct":False,"eligible":False,"margin":0,"evidence":0,"support":0,"group":group_key(row),"unseen":True})
            continue
        sid,score,evidence=ranked[0]
        support=model[row["word"]][sid]["n"]
        out.append({"word":row["word"],"correct":sid==row["gold"],"eligible":len(ranked)>1 and evidence>=1,"margin":score-ranked[1][1] if len(ranked)>1 else 0,"evidence":evidence,"support":support,"group":group_key(row),"unseen":row["gold"] not in model[row["word"]]})
    return out

def accepts(p,gate):
    return p["eligible"] and p["margin"]>=gate["margin"] and p["evidence"]>=gate["evidence"] and p["support"]>=gate["support"]

def measure(rows,gate):
    n=len(rows);count=correct=0;groups=collections.defaultdict(list);words=collections.defaultdict(lambda:[0,0,0])
    for p in rows:
        w=words[p["word"]];w[0]+=1
        if gate is None or not accepts(p,gate):continue
        count+=1;correct+=int(p["correct"]);w[1]+=1;w[2]+=int(p["correct"])
        groups[p["group"]].append(p["correct"])
    # Conservative additional diagnostic: all assertions in a sentence must be correct.
    group_correct=sum(all(g) for g in groups.values())
    return {"n":n,"asserted":count,"correct":correct,"precision":correct/count if count else None,"coverage":count/n if n else 0,
            "rowWilsonLower":wilson_lower(correct,count),"assertedGroups":len(groups),"fullyCorrectGroups":group_correct,
            "groupWilsonLower":wilson_lower(group_correct,len(groups)),
            "macroCoverage":sum(v[1]/v[0] for v in words.values())/len(words) if words else 0,
            "wordsWithAssertions":sum(v[1]>0 for v in words.values()),"words":len(words),
            "unseenGold":sum(p["unseen"] for p in rows),"topChoiceAccuracy":sum(p["correct"] for p in rows)/n if n else None}

def select(rows):
    # Search solely on selection split. A separate confirmation split evaluates the chosen gate.
    trials=[]
    for margin in (0,.5,1,1.5,2,3,4,5,6,8):
        for evidence in (1,3,5):
            for support in (2,5,10):
                gate={"margin":margin,"evidence":evidence,"support":support}
                result=measure(rows,gate)
                trials.append((gate,result))
    # Require both row- and sentence-group diagnostics to meet the lower-bound target.
    feasible=[(g,r) for g,r in trials if r["asserted"]>=50 and r["rowWilsonLower"]>=TARGET and r["groupWilsonLower"]>=TARGET]
    if not feasible:return None,None,len(trials)
    gate,result=max(feasible,key=lambda x:(x[1]["coverage"],x[1]["groupWilsonLower"],-x[0]["margin"],-x[0]["evidence"],-x[0]["support"]))
    return gate,result,len(trials)

def main():
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,_=read_groups(a.train)
    original_train,dev=split_rows(rows)
    fitting,selection,confirmation=partition(original_train)
    assert not {group_key(r) for r in original_train}&{group_key(r) for r in dev}
    model=fit(fitting)
    # Freeze weight rather than tune on the known development benchmark.
    weight=.5
    sel=predictions(model,selection,weight)
    gate,selected,trials=select(sel)
    confirm=measure(predictions(model,confirmation,weight),gate)
    passed=bool(gate and confirm["asserted"]>=50 and confirm["rowWilsonLower"]>=TARGET and confirm["groupWilsonLower"]>=TARGET)
    # Fail closed: a gate that does not confirm is never treated as a certified rule.
    development_predictions=predictions(model,dev,weight)
    diagnostic=measure(development_predictions,gate)
    accepted=diagnostic if passed else measure(development_predictions,None)
    report={"format":"athenaeum-cwn-confidence-research","schema":1,"targetPrecision":TARGET,"targetCoverage":COVERAGE,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),
            "partitions":{"fit":len(fitting),"selection":len(selection),"confirmation":len(confirmation),"development":len(dev)},
            "weight":weight,"selectionTrials":trials,"gate":gate,"selection":selected,"confirmation":confirm,
            "confirmationPassed":passed,"developmentDiagnostic":diagnostic,"developmentAfterConfirmationGate":accepted,
            "targetAchieved":bool(passed and accepted["coverage"]>=COVERAGE and accepted["rowWilsonLower"]>=TARGET and accepted["groupWilsonLower"]>=TARGET),
            "limitations":["Known development set is not an independent test","Exact normalized sentence separation only; near duplicates and source families may remain","Wilson intervals are descriptive under independence assumptions; repeated headwords and shared sources may violate them","No production assertions or automatic dictionary mapping"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_CALIBRATION "+json.dumps(report,ensure_ascii=False))

if __name__=="__main__":main()

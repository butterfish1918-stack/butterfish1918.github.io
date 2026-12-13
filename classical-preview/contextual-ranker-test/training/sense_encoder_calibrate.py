"""v61: confirm a frozen encoder confidence gate on separate sentence groups."""
import argparse
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,fit,rank,group_key
from sense_encoder import MODEL,REVISION,encode
from sense_distill import prototypes,teacher_scores
from sense_calibrate import partition,measure,TARGET,COVERAGE

def predict(rows,vectors,model,profiles,np):
    out=[]
    for i,r in enumerate(rows):
        word=r["word"];x=vectors.get(i)
        base=rank(model,word,r["text"],.5)
        scores=teacher_scores(r,x,model,profiles,np)
        ordered=sorted(scores,key=lambda s:(-scores[s],s))
        if not ordered:
            out.append({"word":word,"group":group_key(r),"correct":False,"eligible":False,"margin":0,"support":0,"evidence":0,"unseen":True})
            continue
        sid=ordered[0]
        mean,ps=profiles.get(word,(None,{}))
        evidence=next((e for s,_,e in base if s==sid),0)
        available=x is not None and mean is not None and len(ps)>1 and sid in ps and np.linalg.norm(x-mean)>1e-8
        out.append({"word":word,"group":group_key(r),"correct":sid==r["gold"],
                    "eligible":bool(available and len(ordered)>1),
                    "margin":scores[sid]-scores[ordered[1]] if len(ordered)>1 else 0,
                    "evidence":evidence,"support":model[word][sid]["n"],"unseen":r["gold"] not in model[word]})
    return out

def passes(r):
    return (r["asserted"]>=50 and r["assertedGroups"]>=50
            and r["rowWilsonLower"]>=TARGET and r["groupWilsonLower"]>=TARGET)

def choose(rows):
    trials=[]
    for m in (0,1,2,3,4,5,6,7,8,10,12,16):
        for e in (0,1,3):
            for s in (2,5,10):
                gate={"margin":m,"evidence":e,"support":s}
                trials.append((gate,measure(rows,gate)))
    eligible=[(g,r) for g,r in trials if passes(r)]
    selected=max(eligible,key=lambda x:(x[1]["coverage"],x[1]["groupWilsonLower"],-x[0]["margin"],-x[0]["evidence"],-x[0]["support"])) if eligible else (None,None)
    # Diagnostics from selection only; never substitute these for a passing gate.
    frontier=[]
    for minimum in (.90,.925,.95,.975):
        possible=[(g,r) for g,r in trials if r["asserted"]>=50 and r["precision"]>=minimum]
        if possible:
            g,r=max(possible,key=lambda x:(x[1]["coverage"],x[1]["rowWilsonLower"]))
            frontier.append({"minimumObservedPrecision":minimum,"gate":g,"result":r})
    return selected[0],selected[1],len(trials),frontier

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser()
    for name in ("train","report"):p.add_argument("--"+name,required=True)
    a=p.parse_args()
    rows,_=read_groups(a.train);original,dev=split_rows(rows)
    fitting,selection,confirmation=partition(original)
    assert not {group_key(r) for r in original}&{group_key(r) for r in dev}
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,local_files_only=True,use_fast=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    fv,fs=encode(fitting,tokenizer,encoder,torch,np)
    model=fit(fitting);profiles=prototypes(fitting,fv,range(len(fitting)),np)
    sv,ss=encode(selection,tokenizer,encoder,torch,np)
    gate,selected,trials,frontier=choose(predict(selection,sv,model,profiles,np))
    cv,cs=encode(confirmation,tokenizer,encoder,torch,np)
    confirm=measure(predict(confirmation,cv,model,profiles,np),gate)
    passed=bool(gate and passes(confirm))
    dv,ds=encode(dev,tokenizer,encoder,torch,np)
    predictions=predict(dev,dv,model,profiles,np)
    diagnostic=measure(predictions,gate)
    active=diagnostic if passed else measure(predictions,None)
    report={"format":"athenaeum-encoder-confidence-research","schema":1,"sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"model":MODEL,"revision":REVISION,"encoderWeight":16,"lexicalWeight":.5,
            "targetPrecision":TARGET,"targetCoverage":COVERAGE,"partitions":{"fit":len(fitting),"selection":len(selection),"confirmation":len(confirmation),"development":len(dev)},
            "encodingSkips":{"fit":fs,"selection":ss,"confirmation":cs,"development":ds},"trials":trials,"selectionFrontier":frontier,"gate":gate,"selection":selected,"confirmation":confirm,
            "confirmationPassed":passed,"developmentDiagnostic":diagnostic,"developmentAfterConfirmationGate":active,
            "targetAchievedOnDevelopment":bool(passed and active["coverage"]>=COVERAGE and passes(active)),
            "limitations":["Internal calibration partitions drawn from previously used training corpus; not a fresh independent evaluation","Frozen encoder weight selected in earlier development experiments; no official test used","Wilson diagnostics assume independence; exact normalized sentence grouping only","No production gate enabled or dictionary mapping approved"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_ENCODER_CALIBRATION "+json.dumps(report,ensure_ascii=False))
if __name__=="__main__":main()

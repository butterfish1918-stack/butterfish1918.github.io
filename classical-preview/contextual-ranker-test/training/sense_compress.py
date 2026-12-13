"""v58: deterministic pruning and int16 quantization of linear sense students."""
import gzip
import json
import math

CAPS=(256,1024,4096)

def compile_word(word,vectorizer,clf,cap,np):
    if cap not in CAPS:raise ValueError("Unrecognized compression budget")
    names=vectorizer.get_feature_names_out()
    chosen=[]
    for row in clf.coef_:
        ids=np.argsort(-np.abs(row),kind="stable")[:cap]
        chosen.append(sorted(int(i) for i in ids if row[i]!=0))
    used=sorted(set(i for ids in chosen for i in ids))
    remap={i:j for j,i in enumerate(used)}
    rows=[]
    for row,intercept,ids in zip(clf.coef_,clf.intercept_,chosen):
        scale=max((abs(float(row[i])) for i in ids),default=0.)/32767 or 1.
        values=[[remap[i],int(np.clip(np.rint(row[i]/scale),-32767,32767))] for i in ids]
        values=[p for p in values if p[1]]
        rows.append({"scale":scale,"intercept":float(intercept),"weights":values})
    return {"word":word,"classes":[str(x) for x in clf.classes_],"features":[str(names[i]) for i in used],"rows":rows}

def probabilities(entry,z,vectorizer,np):
    from scipy.sparse import csr_matrix
    from scipy.special import expit,softmax
    cols=[vectorizer.vocabulary_[name] for name in entry["features"]]
    ri=[];ci=[];weights=[];bias=[]
    for i,row in enumerate(entry["rows"]):
        bias.append(row["intercept"])
        for j,q in row["weights"]:
            ri.append(i);ci.append(j);weights.append(q*row["scale"])
    w=csr_matrix((weights,(ri,ci)),shape=(len(bias),len(cols)))
    scores=(z[:,cols]@w.T).toarray()+np.array(bias)
    if len(entry["classes"])==2:
        p=expit(scores[:,0]);return np.column_stack([1-p,p])
    return softmax(scores,axis=1)

def new_stats():
    return [{"cap":cap,"correct":0,"covered":0,"referenceAgreement":0,"referenceCorrect":0,
             "words":[],"gates":{str(m):{"asserted":0,"correct":0} for m in (0,.2,.4,.6,.8,.9)}} for cap in CAPS]

def add_constant(stats,word,sid,examples):
    for s in stats:
        correct=sum(r["gold"]==sid for r in examples)
        s["covered"]+=len(examples);s["correct"]+=correct
        s["referenceAgreement"]+=len(examples);s["referenceCorrect"]+=correct
        s["words"].append({"word":word,"classes":[sid],"features":[],"rows":[]})

def add_word(stats,word,v,clf,z,examples,reference,np):
    original=np.argmax(reference,axis=1)
    for s in stats:
        entry=compile_word(word,v,clf,s["cap"],np)
        probs=probabilities(entry,z,v,np)
        s["words"].append(entry)
        active={entry["features"][i] for row in entry["rows"] for i,q in row["weights"] if q}
        active_cols={v.vocabulary_[f] for f in active}
        for j,r in enumerate(examples):
            order=np.argsort(-probs[j],kind="stable")
            best,second=order[:2]
            ok=entry["classes"][best]==r["gold"]
            s["covered"]+=1;s["correct"]+=int(ok)
            s["referenceAgreement"]+=int(best==original[j])
            s["referenceCorrect"]+=int(entry["classes"][original[j]]==r["gold"])
            if not active_cols.intersection(z[j].indices):continue
            margin=float(probs[j,best]-probs[j,second])
            for m,g in s["gates"].items():
                if margin>=float(m):g["asserted"]+=1;g["correct"]+=int(ok)

def finalize(stats,n):
    for s in stats:
        # Serialize exact candidate model locally, including feature names and metadata.
        words=s.pop("words")
        artifact={"format":"athenaeum-pruned-student-research","schema":1,"inventory":"CWN 2.0",
                  "assertionsEnabled":False,"cap":s["cap"],"words":words}
        raw=json.dumps(artifact,ensure_ascii=False,separators=(",",":"),allow_nan=False).encode("utf-8")
        s["jsonBytes"]=len(raw);s["gzipBytes"]=len(gzip.compress(raw,mtime=0))
        s["nonzeroWeights"]=sum(len(row["weights"]) for w in words for row in w["rows"])
        s["accuracy"]=s["correct"]/n
        s["referenceAccuracy"]=s["referenceCorrect"]/n
        s["referenceAgreementRate"]=s["referenceAgreement"]/s["covered"] if s["covered"] else None
        for g in s["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/n
    return stats

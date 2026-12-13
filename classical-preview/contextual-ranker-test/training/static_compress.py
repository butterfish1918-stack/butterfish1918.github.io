"""v72: retain dense semantic coefficients while pruning sparse lexical weights."""
import base64
import gzip
import json
import collections
from sense_compress import probabilities,new_stats,add_constant

class FeatureIndex:
    def __init__(self,vectorizer,dense_count,grammar_count=0):
        self.names=list(vectorizer.get_feature_names_out())+[f"@static:{i}" for i in range(dense_count)]+[f"@grammar:{i}" for i in range(grammar_count)]
        self.vocabulary_={name:i for i,name in enumerate(self.names)}
        if len(self.names)!=len(self.vocabulary_):raise ValueError("Duplicate feature name")
        self.lexical_count=len(vectorizer.vocabulary_)
    def get_feature_names_out(self):return self.names

def compile_static(word,index,clf,cap,np):
    if cap not in (256,1024,4096):raise ValueError("Unexpected lexical budget")
    chosen=[]
    for row in clf.coef_:
        if len(row)!=len(index.names):raise ValueError("Coefficient shape mismatch")
        # Preserve every nonzero semantic coefficient, independently of lexical budget.
        lexical=np.argsort(-np.abs(row[:index.lexical_count]),kind="stable")[:cap]
        dense=range(index.lexical_count,len(row))
        chosen.append(sorted(int(i) for i in [*lexical,*dense] if row[i]!=0))
    used=sorted({i for ids in chosen for i in ids});remap={i:j for j,i in enumerate(used)}
    rows=[]
    for row,bias,ids in zip(clf.coef_,clf.intercept_,chosen):
        scale=max((abs(float(row[i])) for i in ids),default=0.)/32767 or 1.
        weights=[[remap[i],int(np.clip(np.rint(row[i]/scale),-32767,32767))] for i in ids]
        rows.append({"scale":scale,"intercept":float(bias),"weights":[p for p in weights if p[1]]})
    return {"word":word,"classes":[str(x) for x in clf.classes_],"features":[str(index.names[i]) for i in used],"rows":rows}

def add_static(stats,word,index,clf,z,examples,reference,np,fixtures=None):
    original=np.argmax(reference,axis=1)
    for s in stats:
        entry=compile_static(word,index,clf,s["cap"],np)
        probs=probabilities(entry,z,index,np)
        s["words"].append(entry)
        active={index.vocabulary_[entry["features"][i]] for row in entry["rows"] for i,q in row["weights"] if q}
        for j,r in enumerate(examples):
            order=np.argsort(-probs[j],kind="stable");best,second=order[:2]
            if fixtures is not None and s["cap"]==1024:
                fixtures.append({"word":word,"text":r["text"],"gold":r["gold"],"probabilities":[[entry["classes"][k],float(probs[j,k])] for k in order]})
            ok=entry["classes"][best]==r["gold"]
            s["covered"]+=1;s["correct"]+=int(ok)
            s["referenceAgreement"]+=int(best==original[j])
            s["referenceCorrect"]+=int(entry["classes"][original[j]]==r["gold"])
            if not active.intersection(z[j].indices):continue
            margin=float(probs[j,best]-probs[j,second])
            for m,g in s["gates"].items():
                if margin>=float(m):g["asserted"]+=1;g["correct"]+=int(ok)

def finalize_static(stats,n,chars,q,scale,export_dir=None,fusion=None):
    table={"characters":chars,"dimensions":int(q.shape[1]),"scale":scale,"int8Base64":base64.b64encode(q.tobytes()).decode("ascii")}
    for s in stats:
        words=s.pop("words")
        artifact={"format":"athenaeum-static-student-research","schema":1,"inventory":"CWN 2.0","assertionsEnabled":False,
                  "lexicalCap":s["cap"],"teacherMix":.25,"denseScale":1.,"windows":[3,8,24],"table":table,"words":words}
        if fusion is not None:
            artifact.update({"format":"athenaeum-fusion-student-research",**fusion})
        raw=json.dumps(artifact,ensure_ascii=False,separators=(",",":"),allow_nan=False).encode()
        if export_dir is not None and s["cap"]==1024:
            from pathlib import Path
            directory=Path(export_dir);directory.mkdir(parents=True,exist_ok=True)
            (directory/"model.json").write_bytes(raw)
        s["jsonBytes"]=len(raw);s["gzipBytes"]=len(gzip.compress(raw,mtime=0))
        s["tableBytes"]=q.nbytes
        s["nonzeroWeights"]=sum(len(row["weights"]) for w in words for row in w["rows"])
        s["denseNonzeroWeights"]=sum(sum(w["features"][i].startswith("@static:") for i,_ in row["weights"]) for w in words for row in w["rows"])
        if fusion is not None:
            s["grammarNonzeroWeights"]=sum(sum(w["features"][i].startswith("@grammar:") for i,_ in row["weights"]) for w in words for row in w["rows"])
        s["accuracy"]=s["correct"]/n;s["referenceAccuracy"]=s["referenceCorrect"]/n
        s["referenceAgreementRate"]=s["referenceAgreement"]/s["covered"] if s["covered"] else None
        for g in s["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/n
    return stats

"""v96: compressed lexical-neural classifier with exact encoder dependency."""
import gzip
import hashlib
import json
import collections
from pathlib import Path
import numpy as np
from sense_contextual import centered_vectors
from sense_discriminative import vector
from static_compress import compile_static
from sense_compress import probabilities

class NeuralIndex:
    def __init__(self,v,dim):
        self.names=list(v.get_feature_names_out())+[f"@neural:{i}" for i in range(dim+1)]
        self.vocabulary_={name:i for i,name in enumerate(self.names)}
        self.lexical_count=len(v.vocabulary_)

def export_rank(train,dev,tv,dv,directory,dim=64):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    directory=Path(directory)
    dependency=hashlib.sha256((directory/"model.json").read_bytes()).hexdigest()
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    for i,r in enumerate(train):by[r["word"]].append(i)
    for i,r in enumerate(dev):ev[r["word"]].append(i)
    words=[];fixtures=[];correct=reference_correct=agreement=0
    for word,examples in sorted(ev.items()):
        ids=by.get(word,[]);labels=[train[i]["gold"] for i in ids]
        if not ids:raise ValueError("Unrepresented evaluation headword")
        mean=np.mean([tv[i] for i in ids if i in tv],axis=0,dtype=np.float64)
        if mean.shape!=(dim,) or not np.isfinite(mean).all():raise ValueError("Invalid training center")
        if len(set(labels))==1:
            entry={"word":word,"classes":[labels[0]],"features":[],"rows":[]}
            probs=reference=np.ones((len(examples),1))
        else:
            a,b=centered_vectors(ids,examples,tv,dv,np,dim)
            v=DictVectorizer(sparse=True)
            x=v.fit_transform([vector(word,train[i]["text"]) for i in ids])
            z=v.transform([vector(word,dev[i]["text"]) for i in examples])
            x=hstack([x,csr_matrix(a*16.)],format="csr")
            z=hstack([z,csr_matrix(b*16.)],format="csr")
            clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0).fit(x,labels)
            reference=clf.predict_proba(z)
            index=NeuralIndex(v,dim)
            entry=compile_static(word,index,clf,1024,np)
            probs=probabilities(entry,z,index,np)
        entry["center"]=mean.tolist();words.append(entry)
        for j,i in enumerate(examples):
            order=np.argsort(-probs[j],kind="stable")
            best=int(order[0]);ref=int(np.argmax(reference[j]))
            gold=dev[i]["gold"]
            correct+=int(entry["classes"][best]==gold)
            reference_correct+=int(entry["classes"][ref]==gold)
            agreement+=int(best==ref)
            fixtures.append({"word":word,"text":dev[i]["text"],"gold":gold,
                             "probabilities":[[entry["classes"][k],float(probs[j,k])] for k in order]})
    raw=json.dumps({"format":"athenaeum-neural-rank-research","schema":1,"inventory":"CWN 2.0",
                    "assertionsEnabled":False,"encoderSha256":dependency,"dimensions":dim,
                    "contextScale":16,"lexicalCap":1024,"words":words},ensure_ascii=False,
                   separators=(",",":"),allow_nan=False).encode()
    (directory/"rank.json").write_bytes(raw)
    (directory/"rank-fixtures.json").write_text(json.dumps(fixtures,ensure_ascii=False),encoding="utf-8")
    report={"n":len(dev),"correct":correct,"accuracy":correct/len(dev),"referenceCorrect":reference_correct,
            "referenceAccuracy":reference_correct/len(dev),"agreement":agreement/len(dev),
            "jsonBytes":len(raw),"gzipBytes":len(gzip.compress(raw,mtime=0)),"encoderSha256":dependency,
            "sha256":hashlib.sha256(raw).hexdigest(),"assertionsEnabled":False}
    (directory/"rank-export-report.json").write_text(json.dumps(report)+"\n",encoding="utf-8")
    print("NEURAL_RANK_EXPORT "+json.dumps(report),flush=True)
    return report

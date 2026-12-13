"""v69: predicted grammatical evidence for lexical sense ranking, research only."""
import argparse
import base64
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,group_key,occurrence,signature
from sense_discriminative import vector
from sequence_boundaries import separator,decode,spans
from joint_sequence import TAGS

def target_run(word,text):
    pair=occurrence(word,text)
    if pair is None or not word or any(map(separator,word)):return None
    l,r=pair
    left=[]
    for c in reversed(l[-24:]):
        if separator(c):break
        left.append(c)
    right=[]
    for c in r[:24]:
        if separator(c):break
        right.append(c)
    a="".join(reversed(left));b="".join(right)
    return a+word+b,len(a),len(a)+len(word)

def constrained_path(boundary,start,end):
    # BMES additive scores with legal transitions: the supplied target
    # partitions the optimal constrained path into independent legal runs.
    if not 0<=start<end<=len(boundary):raise ValueError("Invalid target span")
    before=decode(boundary[:start])
    after=decode(boundary[end:])
    width=end-start
    target=[3] if width==1 else [0]+[1]*(width-2)+[2]
    return before+target+after

def grammatical_features(boundary,pos,start,end,np,constrain=False):
    if not 0<=start<end<=len(boundary) or len(pos)!=len(boundary):raise ValueError("Invalid target span")
    path=sorted(spans(decode(boundary)))
    f={}
    def add(prefix,l,r):
        scores=np.mean(pos[l:r],axis=0)
        probs=np.exp(scores-np.max(scores));probs/=probs.sum()
        for k,p in enumerate(probs):f[prefix+":"+TAGS[k]]=float(p)
    add("target",start,end)
    f["boundary:aligned" if (start,end) in path else "boundary:conflict"]=1.
    if constrain:
        constrained=constrained_path(boundary,start,end)
        original=decode(boundary)
        delta=sum(float(boundary[i][a])-float(boundary[i][b]) for i,(a,b) in enumerate(zip(original,constrained)))
        f["boundary:constraint-cost"]=min(1.,max(0.,delta)/20.)
        path=sorted(spans(constrained))
    left=[(l,r) for l,r in path if r<=start][-2:][::-1]
    right=[(l,r) for l,r in path if l>=end][:2]
    for name,neighbors in (("L",left),("R",right)):
        for i in range(2):
            if i<len(neighbors):add(name+str(i+1),*neighbors[i])
            else:f[name+str(i+1)+":missing"]=1.
    return f

def load_joint(path,torch,np):
    from torch import nn
    from torch.nn.utils.rnn import pack_padded_sequence,pad_packed_sequence
    raw=json.loads(Path(path).read_text(encoding="utf-8"))
    chars=raw["characters"]
    if raw.get("format")!="athenaeum-joint-lstm-research" or raw.get("schema")!=1 or raw.get("assertionsEnabled") is not False or tuple(raw["tags"])!=TAGS or raw.get("hidden")!=64 or raw.get("embedding")!=64 or len(chars)>20000 or len(set(chars))!=len(chars) or any(len(c)!=1 for c in chars):
        raise ValueError("Unexpected joint model")
    class Net(nn.Module):
        def __init__(self):
            super().__init__()
            self.embedding=nn.Embedding(len(chars)+2,64,padding_idx=0)
            self.rnn=nn.LSTM(64,64,batch_first=True,bidirectional=True)
            self.out=nn.Linear(128,4);self.pos=nn.Linear(128,len(TAGS))
        def forward(self,x,lengths):
            packed=pack_padded_sequence(self.embedding(x),lengths,batch_first=True,enforce_sorted=False)
            h,_=self.rnn(packed);h,_=pad_packed_sequence(h,batch_first=True,total_length=x.shape[1])
            return self.out(h),self.pos(h)
    model=Net();expected=model.state_dict()
    if set(raw["tensors"])!=set(expected):raise ValueError("Tensor inventory mismatch")
    weights={}
    for name,t in expected.items():
        row=raw["tensors"][name]
        if tuple(row["shape"])!=tuple(t.shape):raise ValueError("Tensor shape mismatch")
        a=np.frombuffer(base64.b64decode(row["data"],validate=True),dtype="<f4")
        if a.size!=t.numel() or not np.isfinite(a).all() or np.max(np.abs(a))>1000:raise ValueError("Invalid tensor")
        weights[name]=torch.from_numpy(a.copy().reshape(t.shape))
    model.load_state_dict(weights,strict=True)
    return model.eval(),{c:i+2 for i,c in enumerate(chars)}

def normalize_run(run,convert):
    # One character at a time: no phrase expansion, contraction or offset drift.
    text,start,end=run
    mapped=[]
    for c in text:
        x=convert(c)
        mapped.append(x if isinstance(x,str) and len(x)==1 and not separator(x) else c)
    return "".join(mapped),start,end

def predict_features(rows,model,ids,torch,np,convert=None,constrain=False):
    result=[{} for _ in rows];items=[]
    for i,r in enumerate(rows):
        run=target_run(r["word"],r["text"])
        if run is not None and convert is not None:run=normalize_run(run,convert)
        if run is not None and len(run[0])<=160:items.append((i,*run))
    with torch.inference_mode():
        for j in range(0,len(items),64):
            batch=items[j:j+64];lengths=[len(t) for _,t,_,_ in batch]
            x=torch.zeros((len(batch),max(lengths)),dtype=torch.long)
            for k,(_,text,_,_) in enumerate(batch):x[k,:len(text)]=torch.tensor([ids.get(c,1) for c in text])
            b,p=model(x,lengths)
            for k,(i,text,start,end) in enumerate(batch):
                result[i]=grammatical_features(b[k,:len(text)].numpy(),p[k,:len(text)].numpy(),start,end,np,constrain=constrain)
    return result

def experiment(train,dev,tf,df,np):
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    for i,r in enumerate(train):by[r["word"]].append(i)
    for i,r in enumerate(dev):ev[r["word"]].append(i)
    variants=[("lexical",0.),("grammar-only",1.),("hybrid",.5),("hybrid",2.)]
    results=[{"method":name,"grammarScale":scale,"correct":0,"covered":0,"perWord":[],"gates":{str(m):{"asserted":0,"correct":0} for m in (0,.2,.4,.6,.8,.9)}} for name,scale in variants]
    for word,examples in sorted(ev.items()):
        indices=by.get(word,[]);labels=[train[i]["gold"] for i in indices]
        for out in results:
            name=out["method"];scale=out["grammarScale"];correct=0
            if not indices:
                out["perWord"].append({"word":word,"n":len(examples),"correct":0});continue
            if len(set(labels))==1:
                correct=sum(dev[i]["gold"]==labels[0] for i in examples)
            else:
                def extract(r,g):
                    f={} if name=="grammar-only" else vector(word,r["text"])
                    if scale:f.update({"gram:"+k:v*scale for k,v in g.items()})
                    # Keep empty-context cases in all denominators.
                    f["bias"]=1.
                    return f
                v=DictVectorizer(sparse=True)
                x=v.fit_transform([extract(train[i],tf[i]) for i in indices])
                z=v.transform([extract(dev[i],df[i]) for i in examples])
                clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0).fit(x,labels)
                probs=clf.predict_proba(z)
                for j,i in enumerate(examples):
                    order=np.argsort(-probs[j],kind="stable")
                    best,second=order[:2];ok=str(clf.classes_[best])==dev[i]["gold"];correct+=int(ok)
                    if z[j].nnz<=1:continue
                    margin=float(probs[j,best]-probs[j,second])
                    for m,g in out["gates"].items():
                        if margin>=float(m):g["asserted"]+=1;g["correct"]+=int(ok)
            out["covered"]+=len(examples);out["correct"]+=correct
            out["perWord"].append({"word":word,"n":len(examples),"correct":correct})
    for out in results:
        out["accuracy"]=out["correct"]/len(dev)
        out["macroWordAccuracy"]=sum(w["correct"]/w["n"] for w in out["perWord"])/len(out["perWord"])
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return results

def ud_signatures(path):
    keys=set()
    for block in Path(path).read_text(encoding="utf-8").strip().split("\n\n"):
        forms=[f[1] for l in block.splitlines() if (f:=l.split("\t"))[0].isdigit() and len(f)==10]
        key=signature("".join(forms))
        if key:keys.add(key)
    return keys

def main():
    import numpy as np
    import torch
    p=argparse.ArgumentParser()
    for k in ("cwn","ud-train","model","report"):p.add_argument("--"+k,required=True)
    p.add_argument("--script-ablation",action="store_true")
    p.add_argument("--constraint-ablation",action="store_true")
    a=p.parse_args();rows,_=read_groups(a.cwn);train,dev=split_rows(rows)
    denied=ud_signatures(a.ud_train)
    # Screen full normalized sentence overlap with the grammar training source.
    train2=[r for r in train if group_key(r) not in denied];dev2=[r for r in dev if group_key(r) not in denied]
    if not train2 or not dev2:raise ValueError("Empty screened corpus")
    torch.set_num_threads(4)
    net,ids=load_joint(a.model,torch,np)
    tf=predict_features(train2,net,ids,torch,np);df=predict_features(dev2,net,ids,torch,np)
    report={"format":"athenaeum-sense-grammar-research","schema":1,"sourceHashes":{k:hashlib.sha256(Path(getattr(a,k)).read_bytes()).hexdigest() for k in ("cwn","ud_train","model")},
            "train":len(train2),"development":len(dev2),"excludedOverlap":{"train":len(train)-len(train2),"development":len(dev)-len(dev2)},"grammarAvailable":{"train":sum(bool(x) for x in tf),"development":sum(bool(x) for x in df)},"alignedTarget":{"train":sum("boundary:aligned" in x for x in tf),"development":sum("boundary:aligned" in x for x in df)},"results":experiment(train2,dev2,tf,df,np),
            "limitations":["CWN marked target supplied; neighboring word boundaries and all POS evidence predicted, never gold POS or sense definitions","Grammar model trained on separate UD corpus; exact full normalized overlap screened, near duplicates and pretrained overlap not ruled out","Scores are uncalibrated; development only; no actual construction or dictionary mapping claims","Transient model; no deployment"]}
    if a.script_ablation:
        from opencc import OpenCC
        from functools import lru_cache
        converter=OpenCC("t2s")
        convert=lru_cache(maxsize=32768)(converter.convert)
        # Retain original lexical features and sense IDs. Only the grammatical model sees converted text.
        st=predict_features(train2,net,ids,torch,np,convert)
        sd=predict_features(dev2,net,ids,torch,np,convert)
        def audit(rows):
            runs=[target_run(r["word"],r["text"]) for r in rows]
            runs=[r for r in runs if r is not None]
            return {"runs":len(runs),"changed":sum(normalize_run(r,convert)[0]!=r[0] for r in runs),
                    "unknownBefore":sum(c not in ids for t,_,_ in runs for c in t),
                    "unknownAfter":sum(c not in ids for r in runs for c in normalize_run(r,convert)[0])}
        report["scriptAblation"]={"converter":"opencc-python-reimplemented 0.1.7; t2s per code point",
            "trainAudit":audit(train2),"developmentAudit":audit(dev2),
            "alignedTarget":{"train":sum("boundary:aligned" in x for x in st),"development":sum("boundary:aligned" in x for x in sd)},
            "results":experiment(train2,dev2,st,sd,np),
            "limitations":["Single-character conversion can collapse distinct traditional forms and cannot resolve phrase-specific readings","Same source examples and lexical features in both conditions; original text and offsets unchanged"]}
    if a.constraint_ablation:
        if not a.script_ablation:raise ValueError("Constraint ablation requires script ablation")
        ct=predict_features(train2,net,ids,torch,np,convert,constrain=True)
        cd=predict_features(dev2,net,ids,torch,np,convert,constrain=True)
        def audit_cost(features):
            conflicts=[x for x in features if "boundary:conflict" in x]
            return {"conflicts":len(conflicts),"meanClippedCost":sum(x["boundary:constraint-cost"] for x in conflicts)/max(1,len(conflicts))}
        report["constraintAblation"]={"train":audit_cost(ct),"development":audit_cost(cd),
            "results":experiment(train2,dev2,ct,cd,np),
            "limitations":["Supplied selected target is fixed, not an independently discovered word boundary","Original unconstrained boundary conflict preserved; cost is an uncalibrated feature","Only surrounding segmentation changes; POS logits are not recomputed or gold-conditioned"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("SENSE_GRAMMAR "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

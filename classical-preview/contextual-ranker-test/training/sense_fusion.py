"""v75: matched static semantic, distilled and predicted grammar fusion."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,group_key,signature
from sense_static import vocabulary,build_table,dense_features,mixed_labels
from sense_discriminative import vector
from sense_encoder import MODEL,REVISION,encode
from sense_distill import crossfit
from sense_grammar import load_joint,predict_features,ud_signatures
from joint_sequence import TAGS

# Fixed schema, not learned from development examples.
GRAMMAR_KEYS=tuple([prefix+":"+tag for prefix in ("target","L1","L2","R1","R2") for tag in TAGS]+
                   [p+":missing" for p in ("L1","L2","R1","R2")]+
                   ["boundary:aligned","boundary:conflict","boundary:constraint-cost"])

def grammar_matrix(features,np):
    return np.array([[row.get(k,0.) for k in GRAMMAR_KEYS] for row in features],dtype=np.float32)

def experiment(train,dev,table,tf,df,targets,np,compression=None,fixtures=None):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    if len(train)!=len(tf) or len(dev)!=len(df):raise ValueError("Feature alignment mismatch")
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    for i,r in enumerate(train):by[r["word"]].append(i)
    for i,r in enumerate(dev):ev[r["word"]].append(i)
    variants=[(0.,0.),(0.,.25),(.5,.25),(2.,.25),(2.,0.)]
    if compression is not None:
        from static_compress import FeatureIndex,add_static,add_constant
        variants=[(2.,.25)]
    results=[{"grammarScale":scale,"teacherMix":mix,"correct":0,"covered":0,"perWord":[],
              "gates":{str(m):{"asserted":0,"correct":0} for m in (0,.2,.4,.6,.8,.9)}} for scale,mix in variants]
    gt=grammar_matrix(tf,np);gd=grammar_matrix(df,np)
    for word,examples in sorted(ev.items()):
        indices=by.get(word,[]);rows=[train[i] for i in indices]
        labels=[r["gold"] for r in rows]
        if len(set(labels))>1:
            v=DictVectorizer(sparse=True)
            x=v.fit_transform([vector(word,r["text"]) for r in rows])
            z=v.transform([vector(word,dev[i]["text"]) for i in examples])
            x=hstack([x,csr_matrix(np.stack([dense_features(word,r["text"],table,np) for r in rows]))],format="csr")
            z=hstack([z,csr_matrix(np.stack([dense_features(word,dev[i]["text"],table,np) for i in examples]))],format="csr")
        for out in results:
            scale=out["grammarScale"];mix=out["teacherMix"];correct=0
            if not rows:pass
            elif len(set(labels))==1:
                correct=sum(dev[i]["gold"]==labels[0] for i in examples)
                if compression is not None:add_constant(compression,word,labels[0],[dev[i] for i in examples])
                if fixtures is not None:fixtures.extend({"word":word,"text":dev[i]["text"],"gold":dev[i]["gold"],"probabilities":[[labels[0],1.]]} for i in examples)
            else:
                xx=hstack([x,csr_matrix(gt[indices]*scale)],format="csr") if scale else x
                zz=hstack([z,csr_matrix(gd[examples]*scale)],format="csr") if scale else z
                clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0)
                if mix:
                    src,ys,weights=mixed_labels(rows,targets,mix)
                    clf.fit(xx[src],ys,sample_weight=weights)
                else:clf.fit(xx,labels)
                probs=clf.predict_proba(zz)
                if compression is not None:add_static(compression,word,FeatureIndex(v,198,len(GRAMMAR_KEYS)),clf,zz,[dev[i] for i in examples],probs,np,fixtures=fixtures)
                for j,i in enumerate(examples):
                    order=np.argsort(-probs[j],kind="stable");best,second=order[:2]
                    ok=str(clf.classes_[best])==dev[i]["gold"];correct+=int(ok)
                    if zz[j].nnz==0:continue
                    margin=float(probs[j,best]-probs[j,second])
                    for m,g in out["gates"].items():
                        if margin>=float(m):g["asserted"]+=1;g["correct"]+=int(ok)
            if rows:out["covered"]+=len(examples)
            out["correct"]+=correct
            out["perWord"].append({"word":word,"n":len(examples),"correct":correct})
    for out in results:
        out["accuracy"]=out["correct"]/len(dev)
        out["macroWordAccuracy"]=sum(w["correct"]/w["n"] for w in out["perWord"])/len(out["perWord"])
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return results

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    from opencc import OpenCC
    from functools import lru_cache
    p=argparse.ArgumentParser()
    for k in ("cwn","ud-train","model","report"):p.add_argument("--"+k,required=True)
    p.add_argument("--export-dir")
    p.add_argument("--normalization-file")
    a=p.parse_args();rows,_=read_groups(a.cwn);train,dev=split_rows(rows)
    convert=lru_cache(maxsize=32768)(OpenCC("t2s").convert)
    normalization_hash=None
    if a.export_dir:
        if not a.normalization_file:raise ValueError("Exact normalization file required for fusion export")
        raw=Path(a.normalization_file).read_bytes()
        normalization_hash=hashlib.sha256(raw).hexdigest()
        if normalization_hash!="b033f2e23acfc0a6de73c5045c0460ad3b3e931fc91d3c6c26c75ebf5e135871":raise ValueError("Unexpected normalization checkpoint")
        table_raw=json.loads(raw)
        normalization=dict(table_raw["pairs"])
        # Check every source character against the original converter before using the exported table.
        from export_normalization import accepted
        chars={c for r in rows for c in r["text"]}
        if any(normalization.get(c,c)!=accepted(c,convert(c)) for c in chars):raise ValueError("Normalization differs on corpus characters")
        convert=lambda c:normalization.get(c,c)
    # Screen exact overlap in both original script and a script-normalized representation.
    def canon(s):return signature("".join(convert(c) for c in s))
    denied=ud_signatures(a.ud_train);normalized={canon(s) for s in denied}
    train2=[r for r in train if group_key(r) not in denied and canon(group_key(r)) not in normalized]
    dev2=[r for r in dev if group_key(r) not in denied and canon(group_key(r)) not in normalized]
    if not train2 or not dev2:raise ValueError("Empty screened corpus")
    torch.set_num_threads(4);torch.manual_seed(0)
    net,ids=load_joint(a.model,torch,np)
    tf=predict_features(train2,net,ids,torch,np,convert,constrain=True)
    df=predict_features(dev2,net,ids,torch,np,convert,constrain=True)
    del net
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,local_files_only=True,use_fast=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    chars=vocabulary(train2,tokenizer)
    table,q,scale=build_table(chars,tokenizer,encoder.get_input_embeddings().weight.detach().numpy(),np)
    tv,skips=encode(train2,tokenizer,encoder,torch,np)
    soft,correct=crossfit(train2,tv,np)
    if not soft:raise ValueError("No cross-fitted supervision")
    targets={(train2[i]["word"],train2[i]["text"]):p for i,p in soft.items()}
    del encoder,tv
    compression=None;fixtures=None
    if a.export_dir:
        from sense_compress import new_stats
        from static_compress import finalize_static
        compression=new_stats();fixtures=[]
    report={"format":"athenaeum-static-grammar-fusion-research","schema":1,
            "sourceHashes":{k:hashlib.sha256(Path(getattr(a,k)).read_bytes()).hexdigest() for k in ("cwn","ud_train","model")},
            "train":len(train2),"development":len(dev2),"excludedOverlap":{"train":len(train)-len(train2),"development":len(dev)-len(dev2)},
            "grammarDimensions":len(GRAMMAR_KEYS),"grammarAvailable":{"train":sum(bool(x) for x in tf),"development":sum(bool(x) for x in df)},
            "teacher":{"crossFittedTargets":len(soft),"crossFittedAccuracy":correct/len(soft),"skips":skips},
            "results":experiment(train2,dev2,table,tf,df,targets,np,compression=compression,fixtures=fixtures),
            "limitations":["Matched development controls; no fresh independent evaluation","Supplied target spans; all grammatical features predicted","Traditional-to-simplified conversion used for grammar only; no dictionary mappings","BERT training teacher only; runtime export not included"]}
    if compression is not None:
        report["compression"]=finalize_static(compression,len(dev2),chars,q,scale,export_dir=a.export_dir,
            fusion={"grammarScale":2.,"grammarKeys":list(GRAMMAR_KEYS),"jointSha256":report["sourceHashes"]["model"],"normalization":{"converter":"opencc-python-reimplemented","version":"0.1.7","configuration":"t2s","sha256":normalization_hash}})
        if len(fixtures)!=len(dev2):raise ValueError("Incomplete parity fixture coverage")
        (Path(a.export_dir)/"fixtures.json").write_text(json.dumps(fixtures,ensure_ascii=False),encoding="utf-8")
        report["normalizationSha256"]=normalization_hash
        report["limitations"][-1]="BERT training teacher only; transient fusion export; no deployment"
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("SENSE_FUSION "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

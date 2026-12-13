"""v59: compact static pretrained character vectors, with matched lexical controls."""
import argparse
import collections
import hashlib
import json
import unicodedata
from pathlib import Path
from sense_learn import read_groups,split_rows,occurrence
from sense_discriminative import vector
from sense_encoder import MODEL,REVISION

DIM=32
WINDOWS=(3,8,24)

def vocabulary(rows,tokenizer):
    counts=collections.Counter()
    for r in rows:
        pair=occurrence(r["word"],r["text"])
        if not pair:continue
        for part in (pair[0][-24:],pair[1][:24]):
            counts.update(c for c in part if unicodedata.category(c).startswith("L"))
    return sorted(c for c in counts if c in tokenizer.get_vocab() and c!=tokenizer.unk_token)

def build_table(chars,tokenizer,embedding,np):
    from sklearn.decomposition import PCA
    if len(chars)<DIM:raise ValueError("Insufficient training vocabulary")
    matrix=embedding[[tokenizer.convert_tokens_to_ids(c) for c in chars]]
    projected=PCA(n_components=DIM,svd_solver="randomized",random_state=0).fit_transform(matrix)
    # Fixed train-only coordinate scaling, then quantize the actual inference table.
    projected=projected/np.maximum(projected.std(axis=0),1e-6)
    scale=float(np.max(np.abs(projected)))/127 or 1.
    q=np.clip(np.rint(projected/scale),-127,127).astype(np.int8)
    table={c:q[i].astype(np.float32)*scale for i,c in enumerate(chars)}
    return table,q,scale

def dense_features(word,text,table,np):
    pair=occurrence(word,text)
    size=2*len(WINDOWS)*(DIM+1)
    if pair is None:return np.zeros(size,dtype=np.float32)
    result=[]
    for side,part in enumerate(pair):
        for width in WINDOWS:
            context=part[-width:] if side==0 else part[:width]
            vectors=[table[c] for c in context if c in table]
            if vectors:result.extend(np.mean(vectors,axis=0))
            else:result.extend(np.zeros(DIM,dtype=np.float32))
            result.append(len(vectors)/max(len(context),1))
    return np.array(result,dtype=np.float32)

def mixed_labels(rows,targets,mix):
    classes=sorted({r["gold"] for r in rows})
    src=[];ys=[];weights=[]
    for i,r in enumerate(rows):
        t=targets.get((r["word"],r["text"]),{})
        if not t or mix==0:
            src.append(i);ys.append(r["gold"]);weights.append(1.)
            continue
        if not set(t)<=set(classes) or abs(sum(t.values())-1)>1e-6 or any(w<0 for w in t.values()):
            raise ValueError("Invalid cross-fitted targets")
        for sid in classes:
            w=mix*t.get(sid,0)+(1-mix)*int(sid==r["gold"])
            if w>1e-8:src.append(i);ys.append(sid);weights.append(w)
    return src,ys,weights

def experiment(train,dev,table,np,targets=None,compression=None,fixtures=None):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    by=collections.defaultdict(list);ev=collections.defaultdict(list)
    for r in train:by[r["word"]].append(r)
    for r in dev:ev[r["word"]].append(r)
    variants=[("lexical",0.,0.),("static-only",1.,0.),("hybrid",.25,0.),("hybrid",1.,0.)]
    if targets is not None:
        variants=[("lexical",0.,0.),("lexical",0.,.5),("hybrid",1.,0.),("hybrid",1.,.25),("hybrid",1.,.5)]
    if compression is not None:
        from static_compress import FeatureIndex,add_static,add_constant
        if targets is None:raise ValueError("Compression requires cross-fitted supervision")
        variants=[("hybrid",1.,.25)]
    results=[{"method":name,"denseScale":scale,"teacherMix":mix,"correct":0,"covered":0,"parameterBytes":0,
              "gates":{str(m):{"asserted":0,"correct":0} for m in (0,.2,.4,.6,.8,.9)}} for name,scale,mix in variants]
    for word,rows in by.items():
        examples=ev.get(word,[])
        if not examples:continue
        labels=[r["gold"] for r in rows];classes=set(labels)
        if len(classes)==1:
            if compression is not None:add_constant(compression,word,labels[0],examples)
            if fixtures is not None:
                fixtures.extend({"word":word,"text":r["text"],"gold":r["gold"],"probabilities":[[labels[0],1.]]} for r in examples)
            for out in results:
                out["covered"]+=len(examples);out["correct"]+=sum(r["gold"]==labels[0] for r in examples)
            continue
        v=DictVectorizer(sparse=True)
        x=v.fit_transform([vector(word,r["text"]) for r in rows])
        z=v.transform([vector(word,r["text"]) for r in examples])
        a=np.stack([dense_features(word,r["text"],table,np) for r in rows])
        b=np.stack([dense_features(word,r["text"],table,np) for r in examples])
        for out in results:
            name=out["method"];scale=out["denseScale"]
            if name=="lexical":xx,zz=x,z
            elif name=="static-only":xx,zz=csr_matrix(a),csr_matrix(b)
            else:xx,zz=hstack([x,csr_matrix(a*scale)],format="csr"),hstack([z,csr_matrix(b*scale)],format="csr")
            clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0)
            if out["teacherMix"]:
                src,ys,weights=mixed_labels(rows,targets,out["teacherMix"])
                clf.fit(xx[src],ys,sample_weight=weights)
            else:clf.fit(xx,labels)
            probs=clf.predict_proba(zz)
            if compression is not None:add_static(compression,word,FeatureIndex(v,a.shape[1]),clf,zz,examples,probs,np,fixtures=fixtures)
            out["parameterBytes"]+=4*(clf.coef_.size+clf.intercept_.size)
            for i,r in enumerate(examples):
                order=np.argsort(-probs[i],kind="stable")
                best,second=order[:2]
                ok=str(clf.classes_[best])==r["gold"]
                out["correct"]+=int(ok);out["covered"]+=1
                if zz[i].nnz==0:continue
                margin=float(probs[i,best]-probs[i,second])
                for m,g in out["gates"].items():
                    if margin>=float(m):g["asserted"]+=1;g["correct"]+=int(ok)
    for out in results:
        out["accuracy"]=out["correct"]/len(dev)
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return results

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser()
    for k in ("train","report"):p.add_argument("--"+k,required=True)
    p.add_argument("--distill",action="store_true")
    p.add_argument("--compress-static",action="store_true")
    p.add_argument("--export-dir")
    a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,local_files_only=True,use_fast=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    chars=vocabulary(train,tokenizer)
    table,q,scale=build_table(chars,tokenizer,encoder.get_input_embeddings().weight.detach().numpy(),np)
    targets=None;teacher_report=None
    if a.export_dir and not a.compress_static:raise ValueError("Export requires --compress-static")
    if a.compress_static and not a.distill:raise ValueError("Compression requires --distill")
    if a.distill:
        from sense_encoder import encode
        from sense_distill import crossfit
        tv,skips=encode(train,tokenizer,encoder,torch,np)
        soft,correct=crossfit(train,tv,np)
        if not soft:raise ValueError("No cross-fitted supervision")
        targets={(train[i]["word"],train[i]["text"]):p for i,p in soft.items()}
        teacher_report={"encodedTrain":len(tv),"crossFittedTargets":len(soft),"crossFittedAccuracy":correct/len(soft),"skips":skips}
        del tv
    del encoder
    # Count actual table storage including the character index; not the full student size.
    index=json.dumps(chars,ensure_ascii=False,separators=(",",":")).encode()
    compression=None
    fixtures=[] if a.export_dir else None
    if a.compress_static:
        from sense_compress import new_stats
        from static_compress import finalize_static
        compression=new_stats()
    report={"format":"athenaeum-static-character-research","schema":1,"sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"model":MODEL,"revision":REVISION,
            "train":len(train),"development":len(dev),"dimensions":DIM,"characterCount":len(chars),"tableWeightBytes":q.nbytes,"characterIndexBytes":len(index),"quantizationScale":scale,
            "teacher":teacher_report,"results":experiment(train,dev,table,np,targets=targets,compression=compression,fixtures=fixtures),"limitations":["Static input embeddings, not context-sensitive BERT hidden states","PCA and character inventory fitted only on training contexts; pretrained overlap not ruled out","No BERT inference for student, but classifier and table not yet exported","Development only; no dictionary mappings or production deployment"]}
    if compression is not None:report["compression"]=finalize_static(compression,len(dev),chars,q,scale,export_dir=a.export_dir)
    if a.export_dir:
        if len(fixtures)!=len(dev):raise ValueError("Incomplete parity fixture coverage")
        (Path(a.export_dir)/"fixtures.json").write_text(json.dumps(fixtures,ensure_ascii=False),encoding="utf-8")
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_STATIC "+json.dumps(report,ensure_ascii=False))
if __name__=="__main__":main()

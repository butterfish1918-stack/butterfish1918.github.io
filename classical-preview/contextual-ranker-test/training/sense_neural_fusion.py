"""v94: matched compact neural, static and predicted grammar fusion with screened examples."""
import argparse
import collections
import hashlib
import json
from functools import lru_cache
from pathlib import Path
import numpy as np
import torch
from sense_learn import read_groups,split_rows,group_key,signature
from sense_encoder import MODEL,REVISION,prepare,encode
from sense_neural_student import DIM,teacher_targets,run,input_rows,predict
from sense_contextual import centered_vectors
from sense_discriminative import vector
from sense_static import vocabulary,build_table,dense_features
from sense_grammar import load_joint,predict_features,ud_signatures
from sense_fusion import grammar_matrix,GRAMMAR_KEYS
from sense_gloss import inventory
from sense_example_expansion import expand_examples,combined_weights

# (name, neural scale, static scale, grammar scale, extra weight, balance exponent)
VARIANTS=(
    ("lexical",0.,0.,0.,0.,0.),
    ("neural",16.,0.,0.,0.,0.),
    ("static-grammar",0.,1.,2.,0.,0.),
    ("neural-static",16.,1.,0.,0.,0.),
    ("neural-grammar",16.,0.,2.,0.,0.),
    ("full",16.,1.,2.,0.,0.),
    ("full-balanced",16.,1.,2.,0.,1.),
    ("full-expanded",16.,1.,2.,1.,0.),
    ("full-expanded-balanced",16.,1.,2.,1.,1.),
)

def experiment(train,dev,extra,table,tf,df,ef,tv,dv,ev,dim=DIM):
    from scipy.sparse import csr_matrix,hstack
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    if (len(train),len(dev),len(extra))!=(len(tf),len(df),len(ef)):
        raise ValueError("Grammar feature alignment mismatch")
    rows=train+extra;vectors=dict(tv)
    vectors.update({len(train)+i:x for i,x in ev.items()})
    grammar=grammar_matrix(tf+ef,np);gd=grammar_matrix(df,np)
    by=collections.defaultdict(list);add=collections.defaultdict(list);tests=collections.defaultdict(list)
    for i,r in enumerate(train):by[r["word"]].append(i)
    for i,r in enumerate(extra):add[r["word"]].append(len(train)+i)
    for i,r in enumerate(dev):tests[r["word"]].append(i)
    results=[{"method":name,"neuralScale":n,"staticScale":s,"grammarScale":g,"exampleWeight":w,"balanceExponent":e,
              "correct":0,"covered":0,"rareN":0,"rareCorrect":0,"originalUnseenN":0,"originalUnseenCorrect":0,
              "unseenGoldAfterExpansion":0,"addedRows":0,
              "gates":{str(t):{"asserted":0,"correct":0} for t in (0,.4,.6,.8,.9)}}
             for name,n,s,g,w,e in VARIANTS]
    for word,examples in sorted(tests.items()):
        original=by.get(word,[]);counts=collections.Counter(rows[i]["gold"] for i in original)
        for augmented in (False,True):
            ids=original+(add.get(word,[]) if augmented else [])
            labels=[rows[i]["gold"] for i in ids];classes=set(labels)
            if len(classes)>1:
                a,b=centered_vectors(ids,examples,vectors,dv,np,dim)
                v=DictVectorizer(sparse=True)
                x=v.fit_transform([vector(word,rows[i]["text"]) for i in ids])
                z=v.transform([vector(word,dev[i]["text"]) for i in examples])
                sa=np.stack([dense_features(word,rows[i]["text"],table,np) for i in ids])
                sb=np.stack([dense_features(word,dev[i]["text"],table,np) for i in examples])
            for out in results:
                w=out["exampleWeight"]
                if bool(w)!=augmented:continue
                out["addedRows"]+=len(ids)-len(original)
                predictions=[None]*len(examples);probs=None
                if len(classes)==1:predictions=[labels[0]]*len(examples)
                elif len(classes)>1:
                    xp,zp=[x],[z]
                    for scale,left,right in ((out["neuralScale"],a,b),(out["staticScale"],sa,sb),
                                             (out["grammarScale"],grammar[ids],gd[examples])):
                        if scale:
                            xp.append(csr_matrix(left*scale));zp.append(csr_matrix(right*scale))
                    xx=hstack(xp,format="csr");zz=hstack(zp,format="csr")
                    weights=combined_weights(labels,len(original),w or 1.,out["balanceExponent"],np)
                    clf=LogisticRegression(C=4.,max_iter=400,solver="lbfgs",random_state=0).fit(xx,labels,sample_weight=weights)
                    probs=clf.predict_proba(zz);predictions=clf.classes_[np.argmax(probs,axis=1)]
                for j,i in enumerate(examples):
                    gold=dev[i]["gold"];ok=predictions[j]==gold
                    rare=counts[gold]<20;unseen=counts[gold]==0
                    out["correct"]+=int(ok);out["covered"]+=int(predictions[j] is not None)
                    out["rareN"]+=int(rare);out["rareCorrect"]+=int(ok and rare)
                    out["originalUnseenN"]+=int(unseen);out["originalUnseenCorrect"]+=int(ok and unseen)
                    out["unseenGoldAfterExpansion"]+=int(gold not in classes)
                    if probs is not None and zz[j].nnz:
                        order=np.argsort(-probs[j],kind="stable");margin=float(probs[j,order[0]]-probs[j,order[1]])
                        for threshold,g in out["gates"].items():
                            if margin>=float(threshold):g["asserted"]+=1;g["correct"]+=int(ok)
    for out in results:
        out["accuracy"]=out["correct"]/len(dev)
        out["rareAccuracy"]=out["rareCorrect"]/out["rareN"] if out["rareN"] else None
        out["inventoryCeiling"]=1-out["unseenGoldAfterExpansion"]/len(dev)
        for g in out["gates"].values():
            g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
            g["coverage"]=g["asserted"]/len(dev)
    return results

def main():
    from sklearn.decomposition import PCA
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    from opencc import OpenCC
    p=argparse.ArgumentParser()
    for k in ("cwn","ud-train","model","report"):p.add_argument("--"+k,required=True)
    p.add_argument("--expanded-encoder",action="store_true")
    a=p.parse_args()
    rows,_=read_groups(a.cwn);train,dev=split_rows(rows)
    convert=lru_cache(maxsize=32768)(OpenCC("t2s").convert)
    def canon(s):return signature("".join(convert(c) for c in s))
    denied=ud_signatures(a.ud_train);normalized={canon(s) for s in denied}
    def screen(rs):return [r for r in rs if group_key(r) not in denied and canon(group_key(r)) not in normalized]
    train2,dev2=screen(train),screen(dev)
    profiles,excluded=inventory(a.cwn,{group_key(r) for r in rows})
    extra,rejected=expand_examples(profiles,rows,canon);extra2=screen(extra)
    if not train2 or not dev2:raise ValueError("Empty screened split")
    torch.set_num_threads(4);torch.manual_seed(0)
    joint,jids=load_joint(a.model,torch,np)
    tf=predict_features(train2,joint,jids,torch,np,convert,constrain=True)
    df=predict_features(dev2,joint,jids,torch,np,convert,constrain=True)
    ef=predict_features(extra2,joint,jids,torch,np,convert,constrain=True)
    del joint
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","vocab.txt","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,use_fast=True,local_files_only=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    embeddings=encoder.get_input_embeddings().weight.detach().numpy()
    table,_,_=build_table(vocabulary(train2,tokenizer),tokenizer,embeddings,np)
    chars=sorted({c for r in train2 for c in prepare(r["word"],r["text"])[0]})
    ids={c:i+2 for i,c in enumerate(chars)}
    vocab=tokenizer.get_vocab()
    available=[c for c in chars if c in vocab and c!=tokenizer.unk_token]
    matrix=embeddings[[tokenizer.convert_tokens_to_ids(c) for c in available]]
    projection=PCA(n_components=64,svd_solver="randomized",random_state=0).fit_transform(matrix)
    projection/=np.maximum(projection.std(axis=0),1e-6)
    initial=np.random.default_rng(0).normal(0,.1,size=(len(chars)+2,64)).astype(np.float32)
    initial[0]=0
    for c,x in zip(available,projection):initial[ids[c]]=x
    # Keep the vocabulary and static table fixed to the original corpus in both conditions.
    encoder_rows=train2+extra2 if a.expanded_encoder else train2
    tv,skips=encode(encoder_rows,tokenizer,encoder,torch,np)
    del encoder,embeddings
    targets=teacher_targets(encoder_rows,tv);del tv
    samples=input_rows(extra2,ids)
    def fusion(net,tv,dv):
        # Re-index augmented encoder representations before the downstream ablation.
        # All variants keep original training support strata and the same development rows.
        original={i:tv[i] for i in range(len(train2))}
        additional=({i:tv[len(train2)+i] for i in range(len(extra2))}
                    if a.expanded_encoder else predict(net,samples))
        return experiment(train2,dev2,extra2,table,tf,df,ef,original,dv,additional)
    # Reproduce the verified v92 representation-only architecture first.
    # No assumption that the still-running v93 auxiliary objective is better.
    result=run(encoder_rows,dev2,ids,initial,targets,evaluate_extra=fusion)
    report={"format":"athenaeum-cwn-neural-grammar-fusion-research","schema":1,"teacher":MODEL,"revision":REVISION,
            "sourceHashes":{k:hashlib.sha256(Path(getattr(a,k)).read_bytes()).hexdigest() for k in ("cwn","ud_train","model")},
            "train":len(train2),"development":len(dev2),"extra":len(extra2),"encoderTrainingRows":len(encoder_rows),
            "expandedEncoder":a.expanded_encoder,"teacherTargets":len(targets),"teacherSkips":skips,
            "excludedOverlap":{"train":len(train)-len(train2),"development":len(dev)-len(dev2),"extra":len(extra)-len(extra2)},
            "dictionaryExcluded":excluded,"dictionaryRejected":rejected,"grammarDimensions":len(GRAMMAR_KEYS),
            "grammarAvailable":{"train":sum(bool(x) for x in tf),"development":sum(bool(x) for x in df),"extra":sum(bool(x) for x in ef)},
            **result,
            "limitations":["Encoder vocabulary and static table remain original-training-only; expanded encoder learns screened dictionary contexts as well" if a.expanded_encoder else "Encoder and static table fitted to original training rows only; dictionary expansion affects downstream classifier",
                           "Predicted grammar from separate UD training source; exact script-normalized overlap screened, near duplicates not ruled out",
                           "Static-grammar control uses gold labels without prototype distillation, not the earlier distilled fusion reference",
                           "Supplied target spans; no gold POS in inference; no browser export",
                           "Development comparison, not independent test or production assertions"]}
    if a.expanded_encoder:
        report["limitations"].append("Same epochs and architecture as v94, but additional training rows imply additional optimization steps and changed residual PCA; downstream fusion comparisons retain original support strata")
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_NEURAL_FUSION "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

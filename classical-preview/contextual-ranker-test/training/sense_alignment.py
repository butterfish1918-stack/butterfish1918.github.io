"""v57: cross-lingual dictionary candidate suggestions, never approved mappings."""
import argparse
import collections
import hashlib
import json
from pathlib import Path
from sense_learn import read_groups,split_rows,fit,group_key
from sense_gloss import inventory
from sense_mapping_audit import norm

MODEL="sentence-transformers/paraphrase-multilingual-MiniLM-L12-v2"
REVISION="e8f8c211226b894fcb81acc59f3b34ba3efd5f42"

# Constructed smoke controls only. Not evidence of real dictionary alignment accuracy.
CONTROLS=[
 ("用電話與別人聯絡","make a telephone call","strike someone"),
 ("以球拍擊球的運動","play a racket sport","deposit money at a bank"),
 ("保存金錢的金融機構","financial institution that holds deposits","river bank"),
 ("河流兩旁的土地","land along the edge of a river","financial institution"),
 ("將文字從一種語言轉換為另一種語言","translate text into another language","cook rice"),
 ("用車輛運送貨物","transport goods by vehicle","read a book"),
 ("天空中落下的水滴","rain falling from the sky","a financial loan"),
 ("閱讀並理解書中的文字","read and understand a book","drive a motor vehicle"),
]

def embeddings(texts,tokenizer,model,torch,np):
    out={}
    strings=sorted(set(texts))
    for i in range(0,len(strings),32):
        batch=strings[i:i+32]
        encoded=tokenizer(batch,padding=True,truncation=True,max_length=128,return_tensors="pt")
        with torch.inference_mode():
            h=model(**encoded).last_hidden_state
            mask=encoded["attention_mask"].unsqueeze(-1)
            pooled=(h*mask).sum(1)/mask.sum(1).clamp(min=1)
            pooled=torch.nn.functional.normalize(pooled,p=2,dim=1)
        for t,x in zip(batch,pooled.numpy()):
            if not np.isfinite(x).all():raise ValueError("Nonfinite representation")
            out[t]=x
    return out

def candidate_index(entries):
    index=collections.defaultdict(dict)
    seen=set()
    for e in entries:
        if e.get("kind")!="dictionary":continue
        sid=e["id"]
        if sid in seen:raise ValueError("Duplicate dictionary ID")
        seen.add(sid)
        meaning=e.get("meaning")
        if not isinstance(meaning,str) or not meaning.strip():continue
        for form in [e["term"],*str(e.get("aliases","")).split(";")]:
            if norm(form):index[norm(form)][sid]=meaning
    return index

def propose(model,profiles,index,vectors,np):
    suggestions=[];counts=collections.Counter()
    for word,senses in sorted(model.items()):
        candidates=index.get(norm(word),{})
        for sid in sorted(senses):
            counts["researchSenses"]+=1
            definitions=sorted(profiles.get(word,{}).get(sid,{}).get("definitions",()))
            if not definitions or not candidates:
                counts["missingDefinition" if not definitions else "missingHeadword"]+=1
                continue
            ranked=[]
            for target,meaning in candidates.items():
                score=max(float(np.dot(vectors[d],vectors[meaning])) for d in definitions)
                ranked.append((target,score))
            ranked.sort(key=lambda x:(-x[1],x[0]))
            margin=ranked[0][1]-ranked[1][1] if len(ranked)>1 else None
            counts["rankedSenses"]+=1
            counts["singleCandidate" if margin is None else "multipleCandidates"]+=1
            counts["candidatePairs"]+=len(ranked)
            suggestions.append({"word":word,"researchId":sid,"candidateCount":len(ranked),"topCandidates":[{"dictionaryId":i,"similarity":s} for i,s in ranked[:3]],"margin":margin,"status":"unreviewed","approved":False})
    return suggestions,dict(counts)

def main():
    import numpy as np
    import torch
    from huggingface_hub import snapshot_download
    from transformers import AutoTokenizer,AutoModel
    p=argparse.ArgumentParser()
    for k in ("train","dictionary","report"):p.add_argument("--"+k,required=True)
    a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows);model=fit(train)
    profiles,_=inventory(a.train,{group_key(r) for r in dev})
    entries=json.loads(Path(a.dictionary).read_text(encoding="utf-8"))
    index=candidate_index(entries)
    texts={s for row in CONTROLS for s in row}
    for word,senses in model.items():
        texts.update(index.get(norm(word),{}).values())
        for sid in senses:texts.update(profiles.get(word,{}).get(sid,{}).get("definitions",()))
    torch.set_num_threads(4);torch.manual_seed(0)
    path=snapshot_download(MODEL,revision=REVISION,allow_patterns=["config.json","tokenizer.json","tokenizer_config.json","sentencepiece.bpe.model","special_tokens_map.json","model.safetensors"])
    tokenizer=AutoTokenizer.from_pretrained(path,local_files_only=True,use_fast=True,trust_remote_code=False)
    encoder=AutoModel.from_pretrained(path,local_files_only=True,trust_remote_code=False,use_safetensors=True).eval()
    vectors=embeddings(texts,tokenizer,encoder,torch,np)
    controls=[float(np.dot(vectors[q],vectors[yes]))>float(np.dot(vectors[q],vectors[no])) for q,yes,no in CONTROLS]
    suggestions,counts=propose(model,profiles,index,vectors,np)
    report={"format":"athenaeum-bilingual-alignment-research","schema":1,"model":MODEL,"revision":REVISION,"sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"dictionarySha256":hashlib.sha256(Path(a.dictionary).read_bytes()).hexdigest(),"embeddingTexts":len(texts),"controls":{"correct":sum(controls),"n":len(controls),"scope":"constructed smoke checks only"},"counts":counts,"approvedMappings":0,"limitations":["Similarity is not semantic equivalence or calibrated confidence","No gold cross-dictionary mapping set exists yet","No auto-approval even for a single candidate; no production mapping","Only aggregate report retained; candidate suggestions transient"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("SENSE_ALIGNMENT "+json.dumps(report,ensure_ascii=False))
if __name__=="__main__":main()

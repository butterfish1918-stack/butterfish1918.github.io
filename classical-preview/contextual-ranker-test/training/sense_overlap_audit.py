"""v100: script-normalized exact and conservative near-duplicate screening."""
import argparse
import collections
import hashlib
import json
from functools import lru_cache
from pathlib import Path
from sense_learn import read_groups,split_rows,group_key,signature
from sense_gloss import inventory
from sense_example_expansion import expand_examples,experiment

# A transparent diagnostic definition, not an exhaustive paraphrase detector.
MIN_LENGTH=10
JACCARD=.8
EDIT=.9

def bigrams(text):
    return {text[i:i+2] for i in range(len(text)-1)}

class ContextIndex:
    def __init__(self,keys):
        self.keys=set(keys)
        self.grams={}
        self.postings=collections.defaultdict(list)
        for key in sorted(self.keys):
            if len(key)<MIN_LENGTH:continue
            g=bigrams(key)
            self.grams[key]=g
            for token in g:self.postings[token].append(key)
    def match(self,key):
        from rapidfuzz.distance import Levenshtein
        if key in self.keys:return "exact"
        if len(key)<MIN_LENGTH:return None
        g=bigrams(key)
        if not g:return None
        overlap=collections.Counter()
        for token in g:
            overlap.update(self.postings.get(token,()))
        for candidate,count in overlap.items():
            # Length bound follows from normalized Levenshtein similarity.
            if min(len(key),len(candidate))<EDIT*max(len(key),len(candidate)):continue
            if count/(len(g)+len(self.grams[candidate])-count)<JACCARD:continue
            if Levenshtein.normalized_similarity(key,candidate,score_cutoff=EDIT)>=EDIT:
                return "near"
        return None

def screened(rows,index,canon):
    kept=[];counts=collections.Counter();groups=collections.defaultdict(set)
    # Cache decisions by sentence, not headword or sense.
    match=lru_cache(maxsize=65536)(index.match)
    for r in rows:
        key=canon(group_key(r));reason=match(key)
        if reason:
            counts[reason]+=1;groups[reason].add(key)
        else:kept.append(r)
    return kept,{"rows":dict(counts),"groups":{k:len(v) for k,v in groups.items()}}

def main():
    from opencc import OpenCC
    p=argparse.ArgumentParser()
    p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,_=read_groups(a.train);train,dev=split_rows(rows)
    convert=lru_cache(maxsize=32768)(OpenCC("t2s").convert)
    @lru_cache(maxsize=65536)
    def canon(s):return signature("".join(convert(c) for c in s))
    dev_index=ContextIndex(canon(group_key(r)) for r in dev)
    clean_train,train_audit=screened(train,dev_index,canon)
    profiles,excluded=inventory(a.train,{group_key(r) for r in rows})
    extra,rejected=expand_examples(profiles,rows,canon)
    # Stronger weak-supervision control: no close matches to any original corpus context.
    all_index=ContextIndex(canon(group_key(r)) for r in rows)
    clean_extra,extra_audit=screened(extra,all_index,canon)
    if not clean_train or not clean_extra or not dev:raise ValueError("Empty screened data")
    # Keep evaluation rows identical. No development labels enter overlap decisions.
    base=experiment(train,dev,extra,balanced=True)
    strict=experiment(clean_train,dev,clean_extra,balanced=True)
    def compact(results):
        return [{k:v for k,v in r.items() if k!="perWord"} for r in results]
    report={"format":"athenaeum-cwn-near-duplicate-audit","schema":1,
            "sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),
            "policy":{"normalization":"NFKC punctuation/space stripped; OpenCC t2s per code point",
                      "minimumNearDuplicateLength":MIN_LENGTH,"minimumBigramJaccard":JACCARD,"minimumEditSimilarity":EDIT},
            "development":len(dev),"training":{"original":len(train),"screened":len(clean_train),**train_audit},
            "dictionary":{"original":len(extra),"screened":len(clean_extra),"priorExactExcluded":excluded,
                          "priorRejected":rejected,**extra_audit},
            "originalResults":compact(base),"screenedResults":compact(strict),
            "limitations":["Exact script-normalized duplicates screened at all lengths; near duplicates only under fixed joint thresholds",
                           "Short paraphrases, source families and broader semantic overlap remain untested",
                           "Evaluation contexts used only for exclusion, never their labels",
                           "Same repeatedly evaluated development split; not independent test",
                           "Only lexical classifier measured; support strata may change after pruning; no production deployment"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("CWN_OVERLAP_AUDIT "+json.dumps(report,ensure_ascii=False),flush=True)
if __name__=="__main__":main()

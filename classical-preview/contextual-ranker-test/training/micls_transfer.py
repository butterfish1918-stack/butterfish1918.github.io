"""v50: shared candidate ranking across headwords, including unseen-word diagnostics."""
import argparse
import collections
import hashlib
import json
import math
from pathlib import Path
from micls_learn import read_micls
from sense_learn import split_rows, group_key, occurrence
from sense_gloss import grams

def overlap(a,b):
    return len(a&b)/math.sqrt(len(a)*len(b)) if a and b else 0.

def pair_features(row,profile):
    # Candidate-side dictionary metadata is permitted; no correct-sense fields.
    pair=occurrence(row["word"],row["text"])
    if pair is None:raise ValueError("Unanchored target")
    if profile["word"]!=row["word"]:raise ValueError("Wrong headword profile")
    left,right=pair
    left=left[-32:];right=right[:32]
    q=grams(left+" "+right);d=grams(profile["definition"])
    q.discard(row["word"]);d.discard(row["word"])
    features={"definitionCosine":overlap(q,d),"definitionShared":math.log1p(len(q&d)),
              "leftCosine":overlap(grams(left),d),"rightCosine":overlap(grams(right),d),
              "nearCosine":overlap(grams(left[-6:]+" "+right[:6]),d),
              "definitionLength":math.log1p(len(profile["definition"])),
              "wordLength":len(row["word"])}
    # Morphological descriptors shared across different words.
    if profile["formation"]:features["formation="+profile["formation"]]=1.
    for field in ("morpheme1","morpheme2"):
        m=profile[field];g=grams(m)
        features[field+"Cosine"]=overlap(q,g)
        features[field+"Shared"]=math.log1p(len(q&g))
        if m and len(m)>1:features[field+"Exact"]=float(m in left or m in right)
    # Shared context/definition lexical matches; no sense ID or raw headword feature.
    for g in q&d:
        if len(g)>=2:features["match="+g]=1.
    for side,part in (("L",left),("R",right)):
        local=part[-3:] if side=="L" else part[:3]
        for i,c in enumerate(reversed(local) if side=="L" else local,1):
            features[f"{side}{i}={c}"]=1.
            if profile["formation"]:features[f"{side}{i}={c}|{profile['formation']}"]=1.
    return features

def fit_shared(rows,profiles):
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    xs=[];ys=[];weights=[]
    for row in rows:
        candidates=sorted(row["candidates"])
        if len(candidates)<2:continue
        for sid in candidates:
            xs.append(pair_features(row,profiles[sid]))
            correct=sid==row["gold"]
            ys.append(int(correct));weights.append(.5 if correct else .5/(len(candidates)-1))
    if not xs or len(set(ys))!=2:raise ValueError("No supervised candidate pairs")
    v=DictVectorizer(sparse=True);x=v.fit_transform(xs)
    clf=LogisticRegression(C=1.,max_iter=300,solver="lbfgs",random_state=0)
    clf.fit(x,ys,sample_weight=weights)
    return v,clf,len(xs)

def evaluate_shared(train,dev,profiles):
    v,clf,pairs=fit_shared(train,profiles)
    freq=collections.Counter((r["word"],r["gold"]) for r in train)
    train_words={r["word"] for r in train}
    out={k:{"correct":0,"unseenCorrect":0} for k in ("frequency","shared","hybrid")}
    n=unseen=0
    for row in dev:
        candidates=sorted(row["candidates"])
        if len(candidates)<2:continue
        n+=1
        new=row["word"] not in train_words;unseen+=new
        logits=clf.decision_function(v.transform([pair_features(row,profiles[s]) for s in candidates]))
        prior=[math.log1p(freq[row["word"],s]) for s in candidates]
        for name,scores in (("frequency",prior),("shared",logits),("hybrid",[a+b for a,b in zip(logits,prior)])):
            best=min(range(len(candidates)),key=lambda i:(-scores[i],candidates[i]))
            ok=candidates[best]==row["gold"]
            out[name]["correct"]+=ok
            out[name]["unseenCorrect"]+=new and ok
    if not n:raise ValueError("No ambiguous evaluation examples")
    for s in out.values():
        s["accuracy"]=s["correct"]/n;s["unseenAccuracy"]=s["unseenCorrect"]/unseen if unseen else None
    return {"trainRows":len(train),"trainHeadwords":len(train_words),"trainingPairs":pairs,"features":len(v.vocabulary_),"evaluated":n,"unseenHeadwordExamples":unseen,"results":out}

def main():
    p=argparse.ArgumentParser();p.add_argument("--train",required=True);p.add_argument("--report",required=True);a=p.parse_args()
    rows,stats,profiles=read_micls(a.train,include_profiles=True)
    train,dev=split_rows(rows)
    # Second, headword-disjoint diagnostic; remove any matching sentence groups from fitting.
    held={r["word"] for r in rows if int(hashlib.sha256(("v50-word:"+r["word"]).encode()).hexdigest()[:16],16)%5==0}
    word_dev=[r for r in dev if r["word"] in held and len(r["candidates"])>1]
    denied={group_key(r) for r in word_dev}
    word_train=[r for r in train if r["word"] not in held and group_key(r) not in denied]
    assert not {r["word"] for r in word_train}&{r["word"] for r in word_dev}
    report={"format":"athenaeum-micls-transfer-research","schema":1,"sourceSha256":hashlib.sha256(Path(a.train).read_bytes()).hexdigest(),"inventoryProfiles":len(profiles),
            "sameSplit":evaluate_shared(train,dev,profiles),"heldHeadwords":evaluate_shared(word_train,word_dev,profiles),
            "limitations":["Supplied candidate sets; not open dictionary retrieval or directly comparable to v48 all-learned-sense ranking","Candidate dictionary profiles available at inference including held-out headwords; no held-headword training labels","Known development partition; official test untouched","Exact normalized overlap only; no cross-inventory mapping or deployment"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("MICLS_TRANSFER "+json.dumps(report,ensure_ascii=False))
if __name__=="__main__":main()

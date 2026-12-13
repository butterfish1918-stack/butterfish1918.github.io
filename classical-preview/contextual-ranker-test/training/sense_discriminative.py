"""v43: per-headword sparse logistic classification; no gold metadata at prediction."""
import collections
import math
from sense_learn import features, occurrence

def vector(word,text,extended=False):
    f={k:1.0 for k in features(word,text)}
    if not extended:return f
    pair=occurrence(word,text)
    if pair is None:return f
    for side,part in zip(("L","R"),pair):
        near=part[-12:] if side=="L" else part[:12]
        # Prefix/suffix strings of the selected occurrence's immediate context.
        for n in range(2,min(6,len(near))+1):
            g=near[-n:] if side=="L" else near[:n]
            f[f"edge:{side}:{g}"]=1.0
        for i,c in enumerate(reversed(near) if side=="L" else near,1):
            if c.isdigit():f[f"num:{side}:{i}"]=1.0
            elif c.isascii() and c.isalpha():f[f"latin:{side}:{i}"]=1.0
    return f

def experiment(train,dev,C,extended=False):
    import numpy as np
    from sklearn.feature_extraction import DictVectorizer
    from sklearn.linear_model import LogisticRegression
    grouped=collections.defaultdict(list)
    for r in train:grouped[r["word"]].append(r)
    test=collections.defaultdict(list)
    for i,r in enumerate(dev):test[r["word"]].append((i,r))
    results={};vocab=0;parameters=0
    for word,rows in grouped.items():
        if word not in test:continue
        labels=[r["gold"] for r in rows]
        counts=collections.Counter(labels)
        v=DictVectorizer(sparse=True)
        x=v.fit_transform([vector(word,r["text"],extended) for r in rows])
        examples=test[word]
        z=v.transform([vector(word,r["text"],extended) for _,r in examples])
        vocab+=len(v.vocabulary_)
        if len(counts)==1:
            sid=next(iter(counts))
            for i,r in examples:results[i]=(sid,False,0.,r["gold"] not in counts)
            continue
        clf=LogisticRegression(C=C,max_iter=400,solver="lbfgs",random_state=0)
        clf.fit(x,labels)
        parameters+=clf.coef_.size+clf.intercept_.size
        probs=clf.predict_proba(z)
        for k,(i,r) in enumerate(examples):
            order=np.argsort(-probs[k],kind="stable")
            best,second=order[:2]
            # Margin is a ranking score, not a calibrated reliability probability.
            margin=float(probs[k,best]-probs[k,second])
            results[i]=(str(clf.classes_[best]),z[k].nnz>0,margin,r["gold"] not in counts)
    correct=covered=unseen=0;perword=collections.defaultdict(lambda:[0,0])
    gates={str(m):{"asserted":0,"correct":0} for m in (0,.1,.2,.4,.6,.8,.9)}
    for i,r in enumerate(dev):
        perword[r["word"]][1]+=1
        if i not in results:unseen+=1;continue
        guess,eligible,margin,missing=results[i]
        ok=guess==r["gold"];correct+=ok;covered+=1;unseen+=missing
        perword[r["word"]][0]+=ok
        if eligible:
            for m,g in gates.items():
                if margin>=float(m):g["asserted"]+=1;g["correct"]+=ok
    for g in gates.values():
        g["precision"]=g["correct"]/g["asserted"] if g["asserted"] else None
        g["coverage"]=g["asserted"]/len(dev)
    return {"C":C,"extended":extended,"n":len(dev),"correct":correct,"covered":covered,"unseenGold":unseen,"accuracy":correct/len(dev),"macroWordAccuracy":sum(c/n for c,n in perword.values())/len(perword),"featureVocabulary":vocab,"denseParameterCount":parameters,"gates":gates}

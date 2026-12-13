"""v35: two-teacher boundary agreement, single-teacher grammar hypotheses. Research only."""
import argparse
import bz2
import collections
import hashlib
import json
import unicodedata
from pathlib import Path
from bulk_learn import han, protected, signature

def eligible(source, denied, modulus=8, limit=12000, stats=None):
    stats = stats if stats is not None else collections.Counter()
    seen = set()
    with bz2.open(source,"rt",encoding="utf-8",errors="strict") as f:
        for line in f:
            stats["rows_read"] += 1
            parts = line.rstrip("\r\n").split("\t",2)
            if len(parts)!=3 or not parts[0].isdigit() or parts[1]!="cmn":
                stats["invalid"]+=1;continue
            sid,_,text=parts
            if not 4<=len(text)<=256 or sum(han(c) for c in text)/len(text)<.7:
                stats["quality_excluded"]+=1;continue
            if any(c.isspace() for c in text):
                stats["whitespace_excluded"]+=1;continue
            key=signature(text)
            if key in denied or key in seen:
                stats["overlap_or_duplicate"]+=1;continue
            seen.add(key)
            if int(key[:16],16)%modulus:
                continue
            stats["sampled"]+=1
            yield text,sid
            if stats["sampled"]>=limit:
                stats["limit_reached"]=1;break

def agreement(text, first, second):
    # Both token streams must reconstruct the entire original text.
    if not first or not second or "".join(first)!=text or "".join(second)!=text:
        return None
    def spans(tokens):
        result=set();i=0
        for token in tokens:
            j=i+len(token)
            if any(han(c) for c in token):
                result.add((i,j))
            i=j
        return result
    a,b=spans(first),spans(second)
    if not a or not b:return None
    return a,b

def partial_labels(text, first, second):
    # Retain only gaps with identical local Han-word spans, not just matching boundary votes.
    agreed=agreement(text,first,second)
    if agreed is None:return []
    a,b=agreed
    if a==b:return []
    shared=a & b
    # Require pure Han spans. Shared interiors supply negative labels;
    # a positive label requires two adjacent shared words.
    pure=sorted((s,e) for s,e in shared if all(han(c) for c in text[s:e]))
    starts={s for s,e in pure}
    labels={}
    for s,e in pure:
        for i in range(s+1,e):labels[i]=-1
        if e in starts:labels[e]=1
    return [[i,labels[i]] for i in sorted(labels)]

def annotation(doc, second):
    a=[t.text for t in doc]
    agreed=agreement(doc.text,a,second)
    if agreed is None:return None,"reconstruction"
    x,y=agreed
    if x!=y:return None,"disagreement"
    tokens=[]
    for i,t in enumerate(doc):
        if not t.pos_ or not t.dep_ or not 0<=t.head.i<len(doc) or doc.text[t.idx:t.idx+len(t.text)]!=t.text:
            return None,"invalid_grammar"
        tokens.append({"form":t.text,"start":t.idx,"end":t.idx+len(t.text),"upos":t.pos_,"dependency":t.dep_,"head":t.head.i,"index":i})
    # Explicitly distinguish two-teacher boundaries from single-teacher grammar.
    return tokens,"accepted"

def main(a):
    import spacy
    import jieba
    nlp=spacy.load("zh_core_web_sm",exclude=["ner"])
    if nlp.meta.get("version")!="3.8.0" or nlp.meta.get("license")!="MIT" or jieba.__version__!="0.42.1":
        raise ValueError("Unexpected teacher version or licence")
    stats=collections.Counter()
    denied=protected(a.reserved,a.benchmark)
    if not 1<=a.limit<=100000 or not 1<=a.modulus<=1000:raise ValueError("Invalid sampling options")
    digest=hashlib.sha256(Path(a.source).read_bytes()).hexdigest()
    source_name="tatoeba"
    source_meta={"name":"Tatoeba Mandarin","license":"CC BY 2.0 FR","sha256":digest,"attribution":"Tatoeba contributors; source sentence URLs in annotations"}
    provenance=[]
    if a.news_metadata or a.news_provenance:
        if not (a.news_metadata and a.news_provenance):
            raise ValueError("News metadata and provenance must be supplied together")
        source_name="wikinews"
        source_meta=json.loads(Path(a.news_metadata).read_text(encoding="utf-8"))
        if source_meta.get("originalSha256")!="70ce7a0b130f78fa81ce996c7189b6a3a923d4c7977a2cee24e565239468ba59":
            raise ValueError("Unexpected Wikinews snapshot")
        source_meta["sha256"]=digest
        provenance=[json.loads(line) for line in Path(a.news_provenance).read_text(encoding="utf-8").splitlines()]
        previous=0
        for row in provenance:
            if row["first"]!=previous+1 or row["last"]<row["first"] or not row["revision"].isdigit():
                raise ValueError("Invalid provenance ranges")
            previous=row["last"]
        if not provenance or previous!=source_meta["stats"]["sentences"]:
            raise ValueError("Incomplete news provenance")
    from bisect import bisect_left
    ends=[row["last"] for row in provenance]
    def origin(sid):
        if source_name=="tatoeba":
            return {"source":"tatoeba","sourceId":sid,"sourceUrl":"https://tatoeba.org/en/sentences/show/"+sid}
        pos=bisect_left(ends,int(sid))
        if pos>=len(provenance) or not provenance[pos]["first"]<=int(sid)<=provenance[pos]["last"]:
            raise ValueError("Missing article provenance")
        row=provenance[pos]
        return {"source":"wikinews","sourceId":sid,"sourceUrl":"https://zh.wikinews.org/wiki/Special:PermanentLink/"+row["revision"],"articleId":row["page"],"revision":row["revision"]}
    words=collections.Counter();tags=collections.Counter();relations=collections.Counter()
    from contextlib import ExitStack
    with ExitStack() as stack:
        out=stack.enter_context(open(a.output,"w",encoding="utf-8"))
        partial=stack.enter_context(open(a.partial_output,"w",encoding="utf-8")) if a.partial_output else None
        for doc,sid in nlp.pipe(eligible(a.source,denied,a.modulus,a.limit,stats),as_tuples=True,batch_size=64):
            second=jieba.lcut(doc.text,HMM=True)
            tokens,status=annotation(doc,second)
            stats[status]+=1
            if not tokens:
                if partial and status=="disagreement":
                    labels=partial_labels(doc.text,[t.text for t in doc],second)
                    if labels:
                        partial.write(json.dumps({**origin(sid),"text":doc.text,"offsetUnit":"Unicode code point","boundaryEvidence":"local shared spans: spacy+ jieba","labels":labels},ensure_ascii=False)+"\n")
                        stats["partialSentences"]+=1
                        stats["partialGaps"]+=len(labels)
                        stats["partialPositive"]+=sum(y==1 for _,y in labels)
                continue
            out.write(json.dumps({**origin(sid),"boundaryEvidence":"exact-span agreement: spacy+ jieba","grammarEvidence":"spaCy only; unverified","offsetUnit":"Unicode code point","tokens":tokens},ensure_ascii=False)+"\n")
            for t in tokens:
                if any(han(c) for c in t["form"]):
                    words[t["form"]]+=1;tags[t["upos"]]+=1;relations[t["dependency"]]+=1
    if not stats["accepted"]:raise ValueError("No agreed annotations")
    report={"format":"athenaeum-teacher-annotation-research","schema":1,"source":source_meta,"sourceKind":source_name,"teachers":{"spacy":spacy.__version__,"model":"zh_core_web_sm 3.8.0","jieba":jieba.__version__,"modelLicense":"MIT","trainingSourceCaveat":"OntoNotes 5 licensed to Explosion; no redistribution of teacher-derived model pending review"},"sampling":{"modulus":a.modulus,"limit":a.limit},"stats":dict(stats),"distinctWords":len(words),"wordOccurrences":sum(words.values()),"uposCounts":dict(tags),"dependencyCounts":dict(relations),"limitations":["Agreement is not ground truth or a calibrated probability","Grammar is from one teacher; dependency labels need mapping to target conventions","Exact overlap exclusions only; mixed scripts; no Classical Chinese transfer","Research-only; not activated in reader"]}
    Path(a.report).write_text(json.dumps(report,ensure_ascii=False)+"\n",encoding="utf-8")
    print("TEACHER_ANNOTATION "+json.dumps(report,ensure_ascii=False))

if __name__=="__main__":
    p=argparse.ArgumentParser()
    for name in ["source","output","report"]:p.add_argument("--"+name,required=True)
    p.add_argument("--reserved",action="append",required=True)
    p.add_argument("--benchmark",action="append",default=[])
    p.add_argument("--partial-output")
    p.add_argument("--news-metadata")
    p.add_argument("--news-provenance")
    p.add_argument("--modulus",type=int,default=8)
    p.add_argument("--limit",type=int,default=12000)
    main(p.parse_args())

"""v32: streaming raw-corpus learning, research only. No word/sense labels inferred."""
import argparse
import bz2
import collections
import hashlib
import json
import re
import sqlite3
import unicodedata
from pathlib import Path

def signature(text):
    text = unicodedata.normalize("NFKC", text).lower()
    return hashlib.sha256("".join(c for c in text if not c.isspace() and unicodedata.category(c)[0] not in "PZ").encode()).hexdigest()

def han(c):
    n = ord(c)
    return 0x3400 <= n <= 0x4DBF or 0x4E00 <= n <= 0x9FFF or 0x20000 <= n <= 0x323AF or 0xF900 <= n <= 0xFAFF

def runs(text):
    run = []
    for c in unicodedata.normalize("NFKC", text):
        if han(c):
            run.append(c)
        elif run:
            yield "".join(run)
            run = []
    if run:
        yield "".join(run)

def protected(paths, benchmarks):
    keys = set()
    for p in paths:
        with open(p, encoding="utf-8") as f:
            words = []
            for line in f:
                if not line.strip():
                    if words:
                        keys.add(signature("".join(words)))
                    words = []
                elif re.match(r"^\d+\t", line):
                    words.append(line.split("\t")[1])
            if words:
                keys.add(signature("".join(words)))
    for p in benchmarks:
        for case in json.loads(Path(p).read_text(encoding="utf-8"))["cases"]:
            keys.add(signature(case["text"]))
    return keys

def learn(source, database, report, reserved, benchmarks, max_rows=1_000_000, source_metadata=None):
    # Fresh run only: no accidental accumulation across snapshots.
    if Path(database).exists():
        raise ValueError("Database already exists")
    if max_rows < 1 or max_rows > 10_000_000:
        raise ValueError("Invalid row limit")
    sha = hashlib.sha256()
    with open(source, "rb") as f:
        for chunk in iter(lambda: f.read(1024*1024), b""):
            sha.update(chunk)
    denied = protected(reserved, benchmarks)
    stats = collections.Counter()
    batch = collections.Counter()
    db = sqlite3.connect(database)
    db.executescript("CREATE TABLE seen (digest TEXT PRIMARY KEY); CREATE TABLE grams (n INTEGER, gram TEXT, count INTEGER NOT NULL, PRIMARY KEY(n,gram));")
    def flush():
        db.executemany("INSERT INTO grams VALUES (?,?,?) ON CONFLICT(n,gram) DO UPDATE SET count=count+excluded.count",
                       ((n,g,count) for (n,g),count in batch.items()))
        batch.clear()
        db.commit()
    with bz2.open(source, "rt", encoding="utf-8", errors="strict") as f:
        for line in f:
            if stats["rows_read"] >= max_rows:
                stats["limit_reached"] = 1
                break
            stats["rows_read"] += 1
            parts = line.rstrip("\r\n").split("\t", 2)
            if len(parts) != 3 or not parts[0].isdigit() or parts[1] != "cmn":
                stats["invalid"] += 1
                continue
            text = parts[2]
            if not 2 <= len(text) <= 512:
                stats["length_rejected"] += 1
                continue
            hs = sum(han(c) for c in text)
            if hs < 2 or hs / len(text) < .5:
                stats["low_han"] += 1
                continue
            digest = signature(text)
            if digest in denied:
                stats["reserved_exact_overlap"] += 1
                continue
            if db.execute("INSERT OR IGNORE INTO seen VALUES (?)", (digest,)).rowcount == 0:
                stats["duplicate"] += 1
                continue
            stats["accepted"] += 1
            for run in runs(text):
                stats["han_characters"] += len(run)
                for n in range(1,5):
                    for i in range(len(run)-n+1):
                        batch[n,run[i:i+n]] += 1
            if stats["accepted"] % 2000 == 0:
                flush()
    flush()
    if stats["accepted"] == 0:
        raise ValueError("No accepted training rows")
    # Export bounded aggregate features; never present raw substrings as words.
    features = {}
    summary = {}
    for n in range(1,5):
        distinct, occurrences = db.execute("SELECT count(*),coalesce(sum(count),0) FROM grams WHERE n=?", (n,)).fetchone()
        summary[str(n)] = {"distinct":distinct,"occurrences":occurrences}
        features[str(n)] = dict(db.execute("SELECT gram,count FROM grams WHERE n=? AND count>=3 ORDER BY count DESC,gram LIMIT 50000", (n,)))
    db.close()
    result = {"format":"athenaeum-raw-ngram-research","schema":1,"language":"cmn","script":"unconverted-mixed","purpose":"research-only","source":{"name":"Tatoeba Mandarin sentences","url":"https://downloads.tatoeba.org/exports/per_language/cmn/cmn_sentences.tsv.bz2","license":"CC BY 2.0 FR","attribution":"Tatoeba contributors (https://tatoeba.org); individual source IDs retained in input snapshot","sha256":sha.hexdigest()},"stats":dict(stats),"reserved_signatures":len(denied),"ngrams":summary,"features":features,"limitations":["Unannotated character sequences, not dictionary words or sense labels","Exact normalised sentence exclusions only; near-duplicate and cross-script leakage remain possible","Mixed scripts retained; no Classical Chinese training"]}
    if source_metadata:
        meta = json.loads(Path(source_metadata).read_text(encoding="utf-8"))
        if not all(meta.get(k) for k in ("name","url","license","attribution","originalSha256")):
            raise ValueError("Incomplete source metadata")
        result["source"] = {**meta, "sha256": sha.hexdigest()}
        result["limitations"].extend(meta.get("limitations", []))
    Path(report).write_text(json.dumps(result,ensure_ascii=False,separators=(",",":"))+"\n",encoding="utf-8")
    print("BULK_LEARN "+json.dumps({k:v for k,v in result.items() if k!="features"},ensure_ascii=False))

if __name__ == "__main__":
    p=argparse.ArgumentParser()
    p.add_argument("--source",required=True)
    p.add_argument("--database",required=True)
    p.add_argument("--report",required=True)
    p.add_argument("--reserved",action="append",required=True)
    p.add_argument("--benchmark",action="append",default=[])
    p.add_argument("--source-metadata")
    p.add_argument("--max-rows",type=int,default=1_000_000)
    a=p.parse_args()
    learn(a.source,a.database,a.report,a.reserved,a.benchmark,a.max_rows,a.source_metadata)

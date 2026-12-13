"""v34: conservative streaming Wikinews prose extraction for research only."""
import argparse
import bz2
import collections
import hashlib
import json
import re
import xml.etree.ElementTree as ET
from pathlib import Path
from bulk_learn import han

URL = "https://openbsd.c3sl.ufpr.br/wikipedia/zhwikinews/20261201/zhwikinews-20261201-pages-articles.xml.bz2"
POLICY = "https://zh.wikinews.org/wiki/Wikinews:%E7%89%88%E6%AC%8A%E8%B3%87%E8%A8%8A"
STOP = re.compile(r"^(?:==+\s*(?:消息來源|消息来源|來源|来源|參考資料|参考资料|相關新聞|相关新闻|外部連結|外部链接|參見|参见|Sources|References)\s*==+)", re.I)
# Accept only simple prose; do not flatten templates, links to files, quotes or tables into artificial sentences.
def passages(raw):
    raw = re.sub(r"<!--.*?-->", "", raw, flags=re.S)
    for line in raw.splitlines():
        line = line.strip()
        if STOP.match(line):
            break
        if not line or line.startswith(("{", "|", "!", "*", "#", ":", ";", "=")):
            continue
        if re.search(r"\{\{|\}\}|<|>|\[\[(?:File|Image|Category|檔案|文件|图像|圖像|分类|分類):|https?://", line, re.I):
            continue
        line = re.sub(r"\[\[([^\[\]|]+)\|([^\[\]|]+)\]\]", r"\2", line)
        line = re.sub(r"\[\[([^\[\]|]+)\]\]", r"\1", line)
        line = re.sub(r"'{2,5}", "", line)
        if any(c in line for c in "[]{}|"):
            continue
        for match in re.finditer(r"[^。！？!?]+[。！？!?]+", line):
            s = match.group().strip()
            if 8 <= len(s) <= 512 and sum(han(c) for c in s) / len(s) >= .7:
                yield s

def convert(source, output, metadata, provenance, max_rows=1_000_000):
    if not 1 <= max_rows <= 10_000_000:
        raise ValueError("Invalid row limit")
    stats = collections.Counter()
    sha = hashlib.sha256()
    with open(source,"rb") as f:
        for chunk in iter(lambda: f.read(1024*1024), b""):
            sha.update(chunk)
    with bz2.open(source,"rb") as f, bz2.open(output,"wt",encoding="utf-8") as out, open(provenance,"w",encoding="utf-8") as prov:
        it = ET.iterparse(f,events=("start","end"))
        _,root = next(it)
        prefix = root.tag.split("}")[0]+"}" if "}" in root.tag else ""
        def value(node,name):
            return node.findtext(prefix+name) or ""
        for event, page in it:
            if event != "end" or page.tag != prefix+"page":
                continue
            stats["pages_read"] += 1
            if value(page,"ns") != "0" or page.find(prefix+"redirect") is not None:
                stats["nonarticle"] += 1
            else:
                rev = page.find(prefix+"revision")
                raw = value(rev,"text") if rev is not None else ""
                pageid = value(page,"id")
                revid = value(rev,"id") if rev is not None else ""
                # Publication marker required; reject drafts and explicit third-party/rights exceptions.
                published = re.search(r"\{\{\s*(?:Publish|Published|發佈|發布|发布|已發布|已发布|已發佈|已發表|已发表)\s*(?:\||\}\})",raw,re.I)
                risky = re.search(r"fair use|合理使用|版权所有|版權所有|非自由|copyrighted|permission only",raw,re.I)
                if not published or risky or not pageid.isdigit() or not revid.isdigit():
                    stats["unverified_or_excluded"] += 1
                else:
                    first = stats["sentences"]+1
                    for s in passages(raw):
                        if stats["sentences"]>=max_rows:
                            break
                        stats["sentences"] += 1
                        out.write(f'{stats["sentences"]}\tcmn\t{s.replace(chr(9)," ")}\n')
                    if stats["sentences"]>=first:
                        stats["pages_accepted"] += 1
                        prov.write(json.dumps({"page":pageid,"revision":revid,"title":value(page,"title"),"timestamp":value(rev,"timestamp"),"first":first,"last":stats["sentences"],"url":"https://zh.wikinews.org/wiki/Special:PermanentLink/"+revid},ensure_ascii=False)+"\n")
            page.clear()
            root.clear()
            if stats["sentences"]>=max_rows:
                stats["limit_reached"]=1
                break
    if not stats["sentences"]:
        raise ValueError("No eligible published prose extracted")
    meta={"name":"Chinese Wikinews, published prose pilot","url":URL,"license":"CC BY 2.5 / CC BY 4.0, subject to article exceptions","attribution":"Chinese Wikinews contributors; see revision-level provenance","policy":POLICY,"originalSha256":sha.hexdigest(),"stats":dict(stats),"limitations":["Conservative publication-template and markup screening, not a complete rights audit","No article creation dates in current-revision dump; licence version not assigned per article","Research aggregates only; no public redistribution of extracted text"]}
    Path(metadata).write_text(json.dumps(meta,ensure_ascii=False)+"\n",encoding="utf-8")
    print("WIKI_INGEST "+json.dumps(meta,ensure_ascii=False))

if __name__=="__main__":
    p=argparse.ArgumentParser()
    for name in ["source","output","metadata","provenance"]:
        p.add_argument("--"+name,required=True)
    p.add_argument("--max-rows",type=int,default=1_000_000)
    a=p.parse_args()
    convert(a.source,a.output,a.metadata,a.provenance,a.max_rows)

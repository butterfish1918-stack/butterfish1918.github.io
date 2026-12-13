"""v80: deterministic single-character OpenCC research map; no phrase conversion."""
import argparse
import gzip
import hashlib
import json
from functools import lru_cache
from importlib.metadata import version
from pathlib import Path
from opencc import OpenCC
from sequence_boundaries import separator

RANGES=((0x3400,0x4dbf),(0x4e00,0x9fff),(0xf900,0xfaff),(0x20000,0x2ffff),(0x30000,0x323af))

def accepted(c,value):
    return value if isinstance(value,str) and len(value)==1 and not separator(value) else c

def export(directory):
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    installed=version("opencc-python-reimplemented")
    if installed!="0.1.7":raise ValueError("Unexpected converter version")
    convert=lru_cache(maxsize=32768)(OpenCC("t2s").convert)
    pairs=[];tested=0;rejected=0
    for lo,hi in RANGES:
        for cp in range(lo,hi+1):
            c=chr(cp);v=convert(c);tested+=1
            value=accepted(c,v)
            if value!=v:rejected+=1
            if value!=c:pairs.append([c,value])
    mapping=dict(pairs)
    for original,expected in (("銀行","银行"),("學習","学习"),("後來","后来"),("𠀀","𠀀")):
        assert "".join(mapping.get(c,c) for c in original)==expected
    raw=json.dumps({"format":"athenaeum-single-character-normalization-research","schema":1,
                    "converter":"opencc-python-reimplemented","version":installed,"configuration":"t2s",
                    "assertionsEnabled":False,"pairs":pairs},ensure_ascii=False,separators=(",",":")).encode("utf-8")
    (directory/"normalization.json").write_bytes(raw)
    # Distinct validation input includes every changed character and unchanged controls.
    cases=[{"source":"".join(p[0] for p in pairs[i:i+64]),"expected":"".join(p[1] for p in pairs[i:i+64])} for i in range(0,len(pairs),64)]
    cases.extend({"source":s,"expected":"".join(accepted(c,convert(c)) for c in s)} for s in ("我在銀行工作。","前文𠀀後文","ASCII 123","學習中文，後來寫作。","髮與發"))
    (directory/"fixtures.json").write_text(json.dumps(cases,ensure_ascii=False),encoding="utf-8")
    report={"format":"athenaeum-normalization-export-report","schema":1,"converter":installed,"testedCodePoints":tested,
            "changedCharacters":len(pairs),"rejectedNonSingleConversions":rejected,"jsonBytes":len(raw),
            "gzipBytes":len(gzip.compress(raw,mtime=0)),"sha256":hashlib.sha256(raw).hexdigest(),
            "limitations":["CJK ranges only; single-character conversion is not full OpenCC phrase conversion",
                           "Research artifact only; rights review required before distributing dictionary-derived data",
                           "No original reader text or dictionary spelling is modified"]}
    (directory/"normalization-report.json").write_text(json.dumps(report)+"\n")
    print("NORMALIZATION_EXPORT "+json.dumps(report),flush=True)

if __name__=="__main__":
    p=argparse.ArgumentParser();p.add_argument("--export-dir",required=True);a=p.parse_args();export(a.export_dir)

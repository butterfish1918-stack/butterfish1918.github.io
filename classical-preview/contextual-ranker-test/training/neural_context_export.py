"""v95: transient portable target-aware neural encoder, no classifier assertions."""
import base64
import gzip
import hashlib
import json
from pathlib import Path
from sense_neural_student import input_rows,predict,DIM

def export_context(net,ids,dev,directory):
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    tensors={}
    for name,t in net.state_dict().items():
        a=t.detach().cpu().numpy().astype("<f4")
        tensors[name]={"shape":list(a.shape),"data":base64.b64encode(a.tobytes()).decode("ascii")}
    raw=json.dumps({"format":"athenaeum-neural-context-research","schema":1,"embedding":64,"hidden":64,
                    "regionDimensions":8,"representationDimensions":DIM,"contextWindow":24,
                    "characters":[c for c,i in sorted(ids.items(),key=lambda p:p[1])],
                    "tensors":tensors,"assertionsEnabled":False},
                    ensure_ascii=False,separators=(",",":")).encode("utf-8")
    (directory/"model.json").write_bytes(raw)
    # Include all development occurrences and explicit offset/unknown-character controls.
    controls=[{"word":"銀行","text":"𠀀<銀行>後。"},{"word":"行","text":"<行>"},
              {"word":"行","text":"甲"*30+"<行>"+"乙"*30},
              {"word":"行","text":"甲行，<行>乙行"}]
    rows=list(dev)+controls
    values=predict(net,input_rows(rows,ids))
    fixtures=[{"word":r["word"],"text":r["text"],"vector":values[i].tolist()} for i,r in enumerate(rows)]
    (directory/"fixtures.json").write_text(json.dumps(fixtures,ensure_ascii=False),encoding="utf-8")
    report={"format":"athenaeum-neural-context-export-report","schema":1,"sha256":hashlib.sha256(raw).hexdigest(),
            "jsonBytes":len(raw),"gzipBytes":len(gzip.compress(raw,mtime=0)),"parameters":sum(p.numel() for p in net.parameters()),
            "development":len(dev),"controls":len(controls),"fixtures":len(fixtures),"assertionsEnabled":False}
    (directory/"export-report.json").write_text(json.dumps(report)+"\n",encoding="utf-8")
    print("NEURAL_CONTEXT_EXPORT "+json.dumps(report),flush=True)

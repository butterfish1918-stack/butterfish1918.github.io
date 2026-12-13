"""v64: export data-only LSTM parameters and transient parity fixtures."""
import base64
import gzip
import hashlib
import json
from pathlib import Path

def export_checkpoint(net,ids,dev,torch,directory):
    from sequence_boundaries import decode
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    tensors={}
    for name,t in net.state_dict().items():
        a=t.detach().cpu().numpy().astype("<f4")
        tensors[name]={"shape":list(a.shape),"data":base64.b64encode(a.tobytes()).decode("ascii")}
    model={"format":"athenaeum-bmes-lstm-research","schema":1,"hidden":64,"embedding":64,
           "characters":[c for c,i in sorted(ids.items(),key=lambda p:p[1])],
           "tensors":tensors,"assertionsEnabled":False}
    raw=json.dumps(model,ensure_ascii=False,separators=(",",":")).encode("utf-8")
    (directory/"model.json").write_bytes(raw)
    fixtures=[];net.eval()
    with torch.inference_mode():
        for part in dev:
            for text,y in part:
                x=torch.tensor([[ids.get(c,1) for c in text]],dtype=torch.long)
                logits=net(x,[len(text)])[0].tolist()
                fixtures.append({"text":text,"gold":list(y),"reference":decode(logits),"logits":logits})
    (directory/"fixtures.json").write_text(json.dumps(fixtures,ensure_ascii=False),encoding="utf-8")
    report={"format":"athenaeum-sequence-export-research","schema":1,"sha256":hashlib.sha256(raw).hexdigest(),
            "jsonBytes":len(raw),"gzipBytes":len(gzip.compress(raw,mtime=0)),"parameters":sum(p.numel() for p in net.parameters()),
            "runs":len(fixtures),"scope":"transient float32 export; no redistribution or activation"}
    (directory/"export-report.json").write_text(json.dumps(report)+"\n")
    print("SEQUENCE_EXPORT "+json.dumps(report),flush=True)

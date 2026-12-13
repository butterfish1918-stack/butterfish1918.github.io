"""v68: transient portable joint boundary and UPOS model."""
import base64
import gzip
import hashlib
import json
from pathlib import Path
from joint_sequence import TAGS
from sequence_boundaries import decode,spans

def export_joint(net,ids,dev,torch,directory):
    directory=Path(directory);directory.mkdir(parents=True,exist_ok=True)
    tensors={}
    for name,t in net.state_dict().items():
        a=t.detach().cpu().numpy().astype("<f4")
        tensors[name]={"shape":list(a.shape),"data":base64.b64encode(a.tobytes()).decode("ascii")}
    model={"format":"athenaeum-joint-lstm-research","schema":1,"hidden":64,"embedding":64,
           "characters":[c for c,i in sorted(ids.items(),key=lambda p:p[1])],"tags":TAGS,
           "tensors":tensors,"assertionsEnabled":False}
    raw=json.dumps(model,ensure_ascii=False,separators=(",",":")).encode("utf-8")
    (directory/"model.json").write_bytes(raw)
    fixtures=[];net.eval()
    with torch.inference_mode():
        for part in dev:
            for text,y,tags,_ in part:
                x=torch.tensor([[ids.get(c,1) for c in text]],dtype=torch.long)
                boundary,pos=net(x,[len(text)])
                b=boundary[0].tolist();p=pos[0];path=decode(b)
                words=[{"start":l,"end":r,"tag":TAGS[int(p[l:r].mean(0).argmax())]} for l,r in sorted(spans(path))]
                fixtures.append({"text":text,"gold":list(y),"goldTags":list(tags),"reference":path,"words":words,"boundary":b,"pos":p.tolist()})
    (directory/"fixtures.json").write_text(json.dumps(fixtures,ensure_ascii=False),encoding="utf-8")
    report={"format":"athenaeum-joint-export-research","schema":1,"sha256":hashlib.sha256(raw).hexdigest(),"jsonBytes":len(raw),
            "gzipBytes":len(gzip.compress(raw,mtime=0)),"parameters":sum(p.numel() for p in net.parameters()),"runs":len(fixtures),
            "scope":"transient research export; no deployment or dictionary assertions"}
    (directory/"export-report.json").write_text(json.dumps(report)+"\n")
    print("JOINT_EXPORT "+json.dumps(report),flush=True)

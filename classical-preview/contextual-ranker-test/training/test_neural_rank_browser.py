"""v97: offline neural ranking across browser engines; synthetic or full trained fixtures."""
import argparse
import base64
import functools
import hashlib
import http.server
import json
import math
import shutil
import struct
import tempfile
import threading
from pathlib import Path
from playwright.sync_api import sync_playwright

MODULES=("neural-rank-sidecar.mjs","neural-context-sidecar.mjs","sense-sidecar.mjs")

def synthetic(root):
    def tensor(shape,value=0.):
        return {"shape":shape,"data":base64.b64encode(struct.pack("<f",value)*math.prod(shape)).decode("ascii")}
    tensors={"embedding.weight":tensor([4,64]),"region.weight":tensor([3,8]),
             "out.weight":tensor([64,128]),"out.bias":tensor([64],.25)}
    for suffix in ("","_reverse"):
        for name,shape in (("weight_ih_l0",[256,72]),("weight_hh_l0",[256,64]),
                           ("bias_ih_l0",[256]),("bias_hh_l0",[256])):
            tensors["rnn."+name+suffix]=tensor(shape)
    encoder={"format":"athenaeum-neural-context-research","schema":1,"embedding":64,"hidden":64,
             "regionDimensions":8,"representationDimensions":64,"contextWindow":24,
             "assertionsEnabled":False,"characters":["行","𠀀"],"tensors":tensors}
    raw=json.dumps(encoder,ensure_ascii=False,separators=(",",":")).encode()
    (root/"model.json").write_bytes(raw)
    rank={"format":"athenaeum-neural-rank-research","schema":1,"inventory":"CWN 2.0",
          "assertionsEnabled":False,"encoderSha256":hashlib.sha256(raw).hexdigest(),
          "dimensions":64,"contextScale":16,"lexicalCap":1024,
          "words":[{"word":"行","center":[0.]*64,"classes":["a","b"],
                    "features":["L1:𠀀","@neural:0","@neural:64"],
                    "rows":[{"scale":.01,"intercept":-1.,"weights":[[0,100],[1,25],[2,5]]}]},
                   {"word":"走","center":[.25]*64,"classes":["a","b","c"],
                    "features":["@neural:0","@neural:64"],
                    "rows":[{"scale":.01,"intercept":1.,"weights":[[0,100]]},
                            {"scale":.01,"intercept":0.,"weights":[[1,100]]},
                            {"scale":.01,"intercept":-1.,"weights":[]}]}]}
    (root/"rank.json").write_text(json.dumps(rank,ensure_ascii=False),encoding="utf-8")
    fixtures=[]
    # Constant .25 representation: centered norm 2, dense[0]=2, presence=16.
    for text,score in (("𠀀<行>後。",1.3),("<行>",.3),("甲"*30+"𠀀<行>"+"乙"*30,1.3),
                       ("甲行，<行>乙行",.3)):
        p=1/(1+math.exp(-score))
        fixtures.append({"word":"行","text":text,"gold":"b","probabilities":[["b",p],["a",1-p]]})
    z=sum(math.exp(s) for s in (1,0,-1))
    fixtures.append({"word":"走","text":"甲<走>乙","gold":"a",
                     "probabilities":[[k,math.exp(s)/z] for k,s in zip(("a","b","c"),(1,0,-1))]})
    (root/"fixtures.json").write_text(json.dumps(fixtures,ensure_ascii=False),encoding="utf-8")

def main():
    p=argparse.ArgumentParser()
    for k in ("encoder","rank","fixtures","report"):p.add_argument("--"+k,required=k=="report")
    a=p.parse_args()
    supplied=[bool(a.encoder),bool(a.rank),bool(a.fixtures)]
    if any(supplied) and not all(supplied):p.error("Supply all three trained artifact paths or none")
    with tempfile.TemporaryDirectory() as d:
        root=Path(d)
        if all(supplied):
            for source,name in ((a.encoder,"model.json"),(a.rank,"rank.json"),(a.fixtures,"fixtures.json")):
                shutil.copyfile(source,root/name)
        else:synthetic(root)
        for name in MODULES:shutil.copyfile(Path(__file__).with_name(name),root/name)
        (root/"index.html").write_text("<!doctype html><meta charset=utf-8><title>Offline neural ranking test</title>")
        server=http.server.ThreadingHTTPServer(("127.0.0.1",0),functools.partial(http.server.SimpleHTTPRequestHandler,directory=d))
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        results=[]
        try:
            with sync_playwright() as pw:
                for engine,viewport in ((pw.chromium,{"width":1280,"height":900}),
                                        (pw.chromium,{"width":390,"height":844}),
                                        (pw.firefox,{"width":1280,"height":900}),
                                        (pw.webkit,{"width":390,"height":844})):
                    browser=engine.launch()
                    context=browser.new_context(viewport=viewport,service_workers="block")
                    try:
                        page=context.new_page();errors=[]
                        page.on("pageerror",lambda e:errors.append(str(e)))
                        page.goto(f"http://127.0.0.1:{server.server_port}/")
                        page.evaluate("""async()=>{
                          const m=await import('./neural-rank-sidecar.mjs');
                          const [encoder,raw,fixtures]=await Promise.all([
                            fetch('./model.json').then(r=>r.arrayBuffer()),
                            fetch('./rank.json').then(r=>r.json()),
                            fetch('./fixtures.json').then(r=>r.json())]);
                          window.harness={m,encoder,raw,fixtures};
                        }""")
                        requests=[]
                        context.on("request",lambda r:requests.append(r.url))
                        context.set_offline(True)
                        result=page.evaluate("""async()=>{
                          const {m,encoder,raw,fixtures}=window.harness;
                          const start=performance.now(),model=await m.loadNeuralRank(raw,encoder),loadMs=performance.now()-start;
                          let rejected=0;
                          for(const bad of [{...raw,encoderSha256:'0'.repeat(64)},{...raw,assertionsEnabled:true},
                              {...raw,words:[{...raw.words[0],center:[0]}]}]){
                            try{await m.loadNeuralRank(bad,encoder);}catch{rejected++;}
                          }
                          const mutated=encoder.slice(0);new Uint8Array(mutated)[0]^=1;
                          try{await m.loadNeuralRank(raw,mutated);}catch{rejected++;}
                          let correct=0,agreement=0,maxError=0,nearTie=0;const times=[];
                          for(const f of fixtures){
                            const start=performance.now(),r=m.rankNeural(model,f.word,f.text);
                            times.push(performance.now()-start);
                            if(r.assertion!==null||r.candidates.length!==f.probabilities.length)throw Error('Candidate mismatch');
                            const expected=new Map(f.probabilities);
                            for(const c of r.candidates){
                              if(!expected.has(c.id)||!Number.isFinite(c.score))throw Error('Invalid candidate');
                              maxError=Math.max(maxError,Math.abs(c.score-expected.get(c.id)));
                            }
                            if(r.candidates[0].id===f.probabilities[0][0])agreement++;
                            else{
                              if(f.probabilities.length<2||f.probabilities[0][1]-f.probabilities[1][1]>=.001)throw Error('Non-tied prediction mismatch');
                              nearTie++;
                            }
                            if(r.candidates[0].id===f.gold)correct++;
                          }
                          const invalid=m.rankNeural(model,raw.words[0].word,'unmarked');
                          if(invalid.candidates.length||invalid.assertion!==null)throw Error('Invalid occurrence accepted');
                          times.sort((a,b)=>a-b);
                          return {n:fixtures.length,correct,agreement:agreement/fixtures.length,maxError,nearTie,rejected,
                                  loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)]};
                        }""")
                        assert result["n"]>0 and result["agreement"]>=.999 and result["maxError"]<.001,result
                        assert result["rejected"]==4 and not requests and not errors,(result,requests,errors)
                        results.append({"engine":engine.name,"viewport":viewport,**result,"offline":True,"networkRequests":len(requests)})
                        print("Neural browser parity passed",engine.name,viewport,flush=True)
                    finally:context.close();browser.close()
        finally:server.shutdown();server.server_close();thread.join()
    report={"format":"athenaeum-neural-rank-browser-research","schema":1,"synthetic":not all(supplied),
            "results":results,"assertionsEnabled":False,
            "limitations":["Synthetic analytical controls only; no trained-model accuracy claims" if not all(supplied) else "Trained development fixtures; not independent test",
                           "Bytes and modules loaded before disconnection; model loading and ranking tested offline, not persistent installation",
                           "Desktop CI with viewport emulation, not physical mobile devices"]}
    Path(a.report).write_text(json.dumps(report)+"\n",encoding="utf-8")
    print("NEURAL_RANK_BROWSER "+json.dumps(report),flush=True)
if __name__=="__main__":main()

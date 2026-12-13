"""v70: joint neural model browser parity without network access during inference."""
import argparse
import functools
import http.server
import json
import shutil
import tempfile
import threading
from pathlib import Path
from playwright.sync_api import sync_playwright

def main():
    p=argparse.ArgumentParser()
    for k in ("model","fixtures","report"):p.add_argument("--"+k,required=True)
    a=p.parse_args()
    with tempfile.TemporaryDirectory() as d:
        root=Path(d)
        shutil.copyfile(a.model,root/"model.json")
        shutil.copyfile(a.fixtures,root/"fixtures.json")
        shutil.copyfile(Path(__file__).with_name("sequence-sidecar.mjs"),root/"sequence-sidecar.mjs")
        (root/"index.html").write_text("<!doctype html><meta charset=utf-8><title>Joint offline parity</title>")
        server=http.server.ThreadingHTTPServer(("127.0.0.1",0),functools.partial(http.server.SimpleHTTPRequestHandler,directory=d))
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        results=[]
        try:
            with sync_playwright() as pw:
                for engine,viewport in ((pw.chromium,{"width":1280,"height":900}),(pw.chromium,{"width":390,"height":844}),(pw.firefox,{"width":1280,"height":900}),(pw.webkit,{"width":390,"height":844})):
                    browser=engine.launch()
                    context=browser.new_context(viewport=viewport,service_workers="block")
                    page=context.new_page();errors=[]
                    page.on("pageerror",lambda e:errors.append(str(e)))
                    page.goto(f"http://127.0.0.1:{server.server_port}/")
                    page.evaluate("""async()=>{const m=await import('./sequence-sidecar.mjs');const raw=await (await fetch('./model.json')).json();const fixtures=await (await fetch('./fixtures.json')).json();const t=performance.now();window.harness={m,model:m.loadSequence(raw),fixtures,loadMs:performance.now()-t};}""")
                    requests=[]
                    context.on("request",lambda r:requests.append(r.url))
                    context.set_offline(True)
                    result=page.evaluate("""()=>{
                      const {m,model,fixtures,loadMs}=window.harness;
                      let sequences=0,tags=0,words=0,characters=0,maxError=0;const times=[];
                      for(const c of fixtures){
                        const t=performance.now(),{boundary,pos}=m.sequenceHeads(model,c.text),path=m.decodeSequence(boundary),out=m.tagSpans(path,pos);times.push(performance.now()-t);
                        if(path.length===c.reference.length&&path.every((v,i)=>v===c.reference[i]))sequences++;
                        if(JSON.stringify(out)===JSON.stringify(c.words))tags++;
                        words+=out.length;characters+=path.length;
                        for(let i=0;i<path.length;i++){
                          for(let k=0;k<4;k++)maxError=Math.max(maxError,Math.abs(boundary[i][k]-c.boundary[i][k]));
                          for(let k=0;k<m.UPOS.length;k++)maxError=Math.max(maxError,Math.abs(pos[i][k]-c.pos[i][k]));
                        }
                      }
                      times.sort((a,b)=>a-b);
                      return {runs:fixtures.length,sequences,tags,words,characters,maxError,loadMs,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)]};
                    }""")
                    assert result["runs"]>0 and result["sequences"]==result["runs"] and result["tags"]==result["runs"],result
                    assert result["maxError"]<.001 and not requests and not errors,(result,requests,errors)
                    results.append({"engine":engine.name,"viewport":viewport,**result,"offline":True,"networkRequests":len(requests)})
                    context.close();browser.close()
        finally:
            server.shutdown();server.server_close();thread.join()
    report={"format":"athenaeum-joint-browser-research","schema":1,"results":results,"limitations":["Model and module loaded locally before disconnection; no persistent storage or reader integration test","Desktop CI hardware with viewport emulation, not actual mobile devices","Research-only model; no dictionary or grammar construction assertions"]}
    Path(a.report).write_text(json.dumps(report)+"\n")
    print("JOINT_BROWSER "+json.dumps(report),flush=True)
if __name__=="__main__":main()

"""v55: actual Chromium worker inference with all external requests disabled."""
import argparse
import functools
import hashlib
import http.server
import json
from pathlib import Path
import shutil
import tempfile
import threading
from playwright.sync_api import sync_playwright

WORKER = r"""
import {loadSenseSidecar,rankSidecar} from './sense-sidecar.mjs';
let model,cases;
self.onmessage=async({data})=>{
 try{
  if(data==='load'){
   const responses=await Promise.all([fetch('./model.json'),fetch('./fixtures.json')]);
   if(responses.some(r=>!r.ok))throw Error('Local asset loading failed');
   const start=performance.now();
   model=loadSenseSidecar(await responses[0].json());
   const loadMs=performance.now()-start;
   cases=await responses[1].json();
   self.postMessage({loaded:true,loadMs,n:cases.length});
  }else if(data==='evaluate'){
   if(!model||!cases)throw Error('Missing local assets');
   let correct=0,agree=0,maxError=0;
   const times=[];
   const start=performance.now();
   for(const c of cases){
    const t=performance.now(),r=rankSidecar(model,c.word,c.text);
    times.push(performance.now()-t);
    if(r.assertion!==null||r.candidates.length!==c.reference.length)throw Error('Unexpected assertion or candidate count');
    const ref=new Map(c.reference);
    for(const v of r.candidates){
     if(!ref.has(v.id))throw Error('Unexpected sense');
     maxError=Math.max(maxError,Math.abs(v.score-ref.get(v.id)));
    }
    const top=r.candidates[0]?.id;
    agree+=+(top===c.reference[0]?.[0]);correct+=+(top===c.gold);
   }
   times.sort((a,b)=>a-b);
   self.postMessage({n:cases.length,agreement:agree/cases.length,accuracy:correct/cases.length,maxError,totalMs:performance.now()-start,p50Ms:times[Math.floor(times.length*.5)],p95Ms:times[Math.floor(times.length*.95)]});
  }
 }catch(e){self.postMessage({error:String(e)});}
};
"""
PAGE = """<!doctype html><meta charset="utf-8"><title>Isolated research worker</title>
<script>window.worker=new Worker('./worker.mjs',{type:'module'});window.callWorker=(cmd)=>new Promise((resolve,reject)=>{worker.onmessage=e=>e.data.error?reject(new Error(e.data.error)):resolve(e.data);worker.onerror=e=>reject(new Error(e.message));worker.postMessage(cmd)});</script>"""

def main():
    p=argparse.ArgumentParser()
    for name in ("model","fixtures","report"):p.add_argument("--"+name,required=True)
    a=p.parse_args()
    results=[]
    with tempfile.TemporaryDirectory() as d:
        root=Path(d)
        shutil.copyfile(a.model,root/"model.json")
        shutil.copyfile(a.fixtures,root/"fixtures.json")
        shutil.copyfile(Path(__file__).with_name("sense-sidecar.mjs"),root/"sense-sidecar.mjs")
        (root/"worker.mjs").write_text(WORKER,encoding="utf-8")
        (root/"index.html").write_text(PAGE,encoding="utf-8")
        server=http.server.ThreadingHTTPServer(("127.0.0.1",0),functools.partial(http.server.SimpleHTTPRequestHandler,directory=d))
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        origin="http://127.0.0.1:"+str(server.server_port)
        try:
            with sync_playwright() as pw:
                browser=pw.chromium.launch()
                for label,options in (("desktop",{"viewport":{"width":1280,"height":900}}),("mobile-emulated",dict(pw.devices["Pixel 7"]))):
                    ctx=browser.new_context(**options,service_workers="block")
                    blocked=[]
                    def route(r):
                        if r.request.url.startswith(origin+"/"):r.continue_()
                        else:blocked.append(r.request.url);r.abort()
                    ctx.route("**/*",route)
                    page=ctx.new_page()
                    page.goto(origin+"/index.html")
                    load=page.evaluate("callWorker('load')")
                    ctx.set_offline(True)
                    # Shut off even local request routes after model acquisition.
                    ctx.unroute("**/*",route)
                    requests=[]
                    def reject(r):
                        requests.append(r.request.url);r.abort()
                    ctx.route("**/*",reject)
                    result=page.evaluate("callWorker('evaluate')")
                    assert result["n"]==load["n"]==4215
                    assert result["agreement"]==1 and result["maxError"]<.04
                    assert not blocked and not requests,(blocked,requests)
                    result.update({"profile":label,"loadMs":load["loadMs"],"offline":True,"networkRequests":len(requests)})
                    results.append(result)
                    ctx.close()
                browser.close()
        finally:
            server.shutdown();server.server_close();thread.join()
    report={"format":"athenaeum-browser-sidecar-research","schema":1,"modelSha256":hashlib.sha256(Path(a.model).read_bytes()).hexdigest(),"results":results,"limitations":["Desktop Chromium and emulated mobile profile on same CI hardware; not physical phone performance","Offline after local acquisition; no persistent installation or offline restart tested","Transient research model and passages; no production integration or assertions"]}
    Path(a.report).write_text(json.dumps(report)+"\n")
    print("SENSE_BROWSER "+json.dumps(report))
if __name__=="__main__":main()

"""v98: atomic bundle replacement and offline reopen on isolated browser storage."""
import functools
import http.server
import json
import shutil
import tempfile
import threading
from pathlib import Path
from playwright.sync_api import sync_playwright
from test_neural_rank_browser import synthetic,MODULES

FILES=(*MODULES,"neural-bundle-store.mjs","neural-research-worker.mjs","neural-research-session.mjs",
       "research-lookup.mjs","sequence-sidecar.mjs","static-sidecar.mjs")

def main():
    with tempfile.TemporaryDirectory() as d:
        root=Path(d);synthetic(root)
        for f in FILES:shutil.copyfile(Path(__file__).with_name(f),root/f)
        (root/"index.html").write_text("<!doctype html><meta charset=utf-8><title>Neural bundle persistence</title>")
        (root/"sw.js").write_text("const FILES="+json.dumps(["./","./index.html"]+["./"+f for f in FILES])+""";
self.addEventListener('install',e=>e.waitUntil(caches.open('neural-bundle-test').then(c=>c.addAll(FILES)).then(()=>self.skipWaiting())));
self.addEventListener('activate',e=>e.waitUntil(self.clients.claim()));
self.addEventListener('fetch',e=>e.respondWith(caches.match(e.request).then(r=>r||fetch(e.request))));
""")
        class Handler(http.server.SimpleHTTPRequestHandler):
            unavailable=False
            denied=0
            def do_GET(self):
                if Handler.unavailable:
                    Handler.denied+=1;self.send_error(503);return
                super().do_GET()
        server=http.server.ThreadingHTTPServer(("127.0.0.1",0),functools.partial(Handler,directory=d))
        thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
        results=[]
        try:
            with sync_playwright() as pw:
                for engine in (pw.chromium,pw.firefox,pw.webkit):
                    Handler.unavailable=False;Handler.denied=0
                    browser=engine.launch();ctx=browser.new_context(service_workers="allow")
                    try:
                        url=f"http://127.0.0.1:{server.server_port}/"
                        page=ctx.new_page();page.goto(url)
                        page.evaluate("async()=>{await navigator.serviceWorker.register('./sw.js');await navigator.serviceWorker.ready;}")
                        page.wait_for_function("!!navigator.serviceWorker.controller")
                        setup=page.evaluate("""async()=>{
                          const s=await import('./neural-bundle-store.mjs');
                          const [encoder,rank]=await Promise.all(['./model.json','./rank.json'].map(async u=>(await fetch(u)).arrayBuffer()));
                          const hash=async b=>Array.from(new Uint8Array(await crypto.subtle.digest('SHA-256',b)),v=>v.toString(16).padStart(2,'0')).join('');
                          const manifest={version:'v1',encoder:{bytes:encoder.byteLength,sha256:await hash(encoder)},
                            rank:{bytes:rank.byteLength,sha256:await hash(rank)}};
                          const check=(v,m)=>{if(!v)throw Error(m);};
                          async function reject(f){let ok=false;try{await f();}catch{ok=true;}check(ok,'Expected rejection');}
                          await s.removeNeuralBundle();
                          localStorage.setItem('reader-note-control','preserve');
                          await s.installNeuralBundle(encoder,rank,manifest);
                          const wrong=encoder.slice(0);new Uint8Array(wrong)[0]^=1;
                          await reject(()=>s.installNeuralBundle(wrong,rank,{...manifest,version:'v2'}));
                          const incompatible={...manifest,version:'v2',encoder:{...manifest.encoder,sha256:await hash(wrong)}};
                          await reject(()=>s.installNeuralBundle(wrong,rank,incompatible));
                          const malformed=JSON.parse(new TextDecoder().decode(rank));malformed.words[0].center=[0];
                          const badRank=new TextEncoder().encode(JSON.stringify(malformed)).buffer;
                          const badManifest={...manifest,version:'v2',rank:{bytes:badRank.byteLength,sha256:await hash(badRank)}};
                          await reject(()=>s.installNeuralBundle(encoder,badRank,badManifest));
                          const controller=new AbortController();
                          const pending=s.installNeuralBundle(encoder,rank,{...manifest,version:'v2'},{signal:controller.signal});
                          controller.abort();await reject(()=>pending);
                          check((await s.readNeuralBundle()).version==='v1','Prior model damaged');
                          const e=encoder.slice(0),r=rank.slice(0),m=structuredClone(manifest);m.version='v2';
                          const updating=s.installNeuralBundle(e,r,m);
                          new Uint8Array(e)[0]^=1;new Uint8Array(r)[0]^=1;m.version='mutated';m.encoder.sha256='0'.repeat(64);
                          await updating;
                          const saved=await s.readNeuralBundle();
                          check(saved.version==='v2'&&saved.encoderSha256===manifest.encoder.sha256&&saved.rankSha256===manifest.rank.sha256,'Snapshot failed');
                          return true;
                        }""")
                        assert setup
                        page.close();Handler.unavailable=True
                        offline=engine.name!="webkit"
                        if offline:ctx.set_offline(True)
                        page=ctx.new_page();page.goto(url,wait_until="domcontentloaded")
                        assert page.evaluate("!!navigator.serviceWorker.controller")
                        result=page.evaluate("""async()=>{
                          const s=await import('./neural-bundle-store.mjs'),r=await import('./neural-rank-sidecar.mjs');
                          const bundle=await s.readNeuralBundle();
                          if(bundle?.version!=='v2'||bundle.assertionsEnabled!==false)throw Error('Missing saved model');
                          const ranked=r.rankNeural(bundle.model,'行','𠀀<行>後。');
                          if(ranked.candidates[0].id!=='b'||ranked.assertion!==null)throw Error('Offline ranking failed');
                          const worker=new Worker('./neural-research-worker.mjs',{type:'module'});
                          async function lookup(id){
                            return new Promise((resolve,reject)=>{
                              const timer=setTimeout(()=>reject(Error('Neural worker timeout')),15000);
                              worker.onmessage=e=>{if(e.data.id===id){clearTimeout(timer);resolve(e.data);}};
                              worker.onerror=e=>{clearTimeout(timer);reject(Error(e.message));};
                              worker.postMessage({kind:'rank',id,text:'𠀀行後。',start:2,end:3});
                            });
                          }
                          try{
                            const response=await lookup(1);
                            if(response.bundle?.version!=='v2'||response.result?.selection.start!==2||
                                response.result?.semantic?.candidates[0]?.id!=='b'||response.assertion!==null)
                              throw Error('Offline worker ranking failed');
                            await s.removeNeuralBundle();
                            worker.postMessage({kind:'invalidate'});
                            const removed=await lookup(2);
                            if(removed.bundle?.status!=='not-installed'||removed.result?.semantic!==null)
                              throw Error('Worker invalidation failed');
                          }finally{worker.terminate();}
                          if(await s.readNeuralBundle()!==null||localStorage.getItem('reader-note-control')!=='preserve')throw Error('Removal isolation failed');
                          return {version:bundle.version,top:ranked.candidates[0].id,byteLength:bundle.byteLength};
                        }""")
                        assert Handler.denied==0,(engine.name,Handler.denied)
                        results.append({"engine":engine.name,"offlineNewPage":offline,"originUnavailable":True,
                                        "atomicReplacement":True,"incompatibleUpdateRejected":True,
                                        "malformedUpdateRejected":True,"cancelledUpdatePreserved":True,
                                        "mutationSnapshot":True,"removalIsolation":True,"offlineWorkerInference":True,"workerInvalidation":True,**result})
                        print("Neural bundle lifecycle passed",engine.name,flush=True)
                    finally:ctx.close();browser.close()
        finally:server.shutdown();server.server_close();thread.join()
    report={"format":"athenaeum-neural-bundle-storage-research","schema":1,"synthetic":True,"results":results,
            "limitations":["Synthetic encoder and ranker; no actual trained pack installed",
                           "Isolated service worker and database; not production reader",
                           "Same browser context across pages, not browser process restart",
                           "WebKit uses denied HTTP responses rather than offline navigation"]}
    Path("neural-bundle-store-report.json").write_text(json.dumps(report)+"\n")
    print("NEURAL_BUNDLE_STORE "+json.dumps(report),flush=True)
if __name__=="__main__":main()

"""Persistent offline storage acceptance using synthetic, non-distributed models."""
import functools
import http.server
import json
import shutil
import tempfile
import threading
from pathlib import Path
from playwright.sync_api import sync_playwright

FILES=["research-model-store.mjs","test-research-model-store.mjs","sequence-sidecar.mjs","static-sidecar.mjs","sense-sidecar.mjs"]
with tempfile.TemporaryDirectory() as d:
    root=Path(d)
    for name in FILES:shutil.copyfile(Path(__file__).with_name(name),root/name)
    (root/"index.html").write_text("<!doctype html><meta charset=utf-8><title>Research model persistence test</title>")
    (root/"sw.js").write_text("""
const FILES="""+json.dumps(["./","./index.html"]+["./"+f for f in FILES])+""";
self.addEventListener('install',e=>e.waitUntil(caches.open('research-model-test').then(c=>c.addAll(FILES)).then(()=>self.skipWaiting())));
self.addEventListener('activate',e=>e.waitUntil(self.clients.claim()));
self.addEventListener('fetch',e=>e.respondWith(caches.match(e.request).then(r=>r||fetch(e.request))));
""")
    server=http.server.ThreadingHTTPServer(("127.0.0.1",0),functools.partial(http.server.SimpleHTTPRequestHandler,directory=d))
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    results=[]
    try:
        with sync_playwright() as p:
            for engine in (p.chromium,p.firefox,p.webkit):
                browser=engine.launch()
                context=browser.new_context(service_workers="allow")
                page=context.new_page()
                url=f"http://127.0.0.1:{server.server_port}/"
                page.goto(url)
                page.evaluate("async()=>{await navigator.serviceWorker.register('./sw.js');await navigator.serviceWorker.ready;}")
                page.wait_for_function("!!navigator.serviceWorker.controller")
                assert page.evaluate("async()=>await (await import('./test-research-model-store.mjs')).setup()")
                page.close()
                context.set_offline(True)
                page=context.new_page();page.goto(url)
                assert page.evaluate("async()=>await (await import('./test-research-model-store.mjs')).offline()")
                results.append({"engine":engine.name,"offlineNewPage":True,"atomicReplacement":True,"failedUpdatePreserved":True,"cancelledUpdatePreserved":True,"independentRemoval":True,"syntheticFixtures":True})
                context.close();browser.close()
    finally:
        server.shutdown();server.server_close();thread.join()
    report={"format":"athenaeum-research-model-storage-test","schema":1,"results":results,"limitations":["Synthetic model fixtures only; no real trained artifact installed","Isolated test service worker; not reader application integration","Same browser context across pages; not browser-process restart or storage eviction test"]}
    Path("research-store-report.json").write_text(json.dumps(report)+"\n")
    print("RESEARCH_STORE "+json.dumps(report))

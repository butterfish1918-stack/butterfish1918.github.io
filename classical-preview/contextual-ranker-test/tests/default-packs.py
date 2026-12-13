"""Default setup: both full packs, one source download, persisted explicit removal."""
from playwright.sync_api import sync_playwright, expect
import pathlib, os, hashlib, http.server, threading, re
RAW=pathlib.Path(os.environ['CLASSICAL_DICTIONARY_TSV']).read_bytes()
assert len(RAW)==25733240
assert hashlib.sha1(b'blob '+str(len(RAW)).encode()+b'\x00'+RAW).hexdigest()=='1960bb42d707939f42c0fc6e8bc96270cead4340'
class Source(http.server.BaseHTTPRequestHandler):
    def do_GET(self):
        self.send_response(200)
        self.send_header('Content-Type','text/tab-separated-values; charset=utf-8')
        self.send_header('Access-Control-Allow-Origin','*')
        self.send_header('Content-Length',str(len(RAW)))
        self.end_headers()
        self.wfile.write(RAW)
server=http.server.ThreadingHTTPServer(('127.0.0.1',8768),Source)
threading.Thread(target=server.serve_forever,daemon=True).start()
URL='http://127.0.0.1:8767/classical-preview/contextual-ranker-test/'
with sync_playwright() as p:
    browser=p.chromium.launch()
    for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
        ctx=browser.new_context(viewport=size,service_workers='allow')
        ctx.route('https://raw.githubusercontent.com/alexamies/chinesenotes.com/**/data/cnotes_zh_en_dict.tsv',lambda route:route.fulfill(status=302,headers={'location':'http://127.0.0.1:8768/dictionary.tsv','access-control-allow-origin':'*'}))
        page=ctx.new_page()
        requests=[]
        page.on('request',lambda r:requests.append(r.url))
        b=lambda n:page.get_by_role('button',name=n,exact=True)
        page.goto(URL)
        expect(b('Classical Desk')).to_be_visible(timeout=30000)
        expect(page.get_by_text('Chinese reference setup complete.',exact=False)).to_be_visible(timeout=120000)
        assert sum('cnotes_zh_en_dict.tsv' in u for u in requests)==1
        b('Classical Desk').click()
        b('Manage packs').click()
        expect(page.get_by_text('49,731 dictionary senses · 18 grammar constructions',exact=True)).to_be_visible(timeout=30000)
        page.get_by_label('Language pack',exact=True).select_option('modern-mandarin-reference')
        expect(page.get_by_text('87,004 dictionary senses · 20 grammar constructions',exact=True)).to_be_visible(timeout=30000)
        b('Remove download').click()
        expect(page.get_by_text('Download removed. Personal notes, examples and review history retained.',exact=True)).to_be_visible()
        page.reload()
        expect(b('Classical Desk')).to_be_visible(timeout=30000)
        b('Classical Desk').click()
        b('Manage packs').click()
        expect(page.get_by_text('49,731 dictionary senses · 18 grammar constructions',exact=True)).to_be_visible(timeout=30000)
        page.get_by_label('Language pack',exact=True).select_option('modern-mandarin-reference')
        expect(b('Install')).to_be_enabled(timeout=30000)
        assert sum('cnotes_zh_en_dict.tsv' in u for u in requests)==1
        b('Install').click()
        expect(page.get_by_text('Pack installed successfully.',exact=True)).to_be_visible(timeout=120000)
        expect(page.get_by_text('87,004 dictionary senses · 20 grammar constructions',exact=True)).to_be_visible(timeout=30000)
        print('Default full packs, shared download, removal persistence and manual reinstall passed',size,flush=True)
        ctx.close()
    browser.close()
server.shutdown()

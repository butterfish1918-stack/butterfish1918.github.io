"""Offline worker and private correction acceptance with full default packs."""
from playwright.sync_api import sync_playwright, expect
import pathlib, os, json, re, http.server, threading
RAW=pathlib.Path(os.environ['CLASSICAL_DICTIONARY_TSV']).read_bytes()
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
OLD='contextual-ranker-test-mandarin-v2'
KEY='contextual-ranker-test-feedback-v1'
texts=['我买了三本书，天气冷了。','工人开货车送货。','银行长今天开会。','这个便是答案。','他走了。','他在了解情况。','我想借你的书。']
segments=[{'id':'pilot-line-'+str(i),'sc':s,'tc':s,'en':'Original test fixture','pinyin':'','category':'Lit'} for i,s in enumerate(texts)]
fixture={'library':[{'id':'pilot-fixture','title':'Ranker acceptance dialogue and prose','category':'Lit','content':segments}],'cards':[],'userDict':{},'segmentationOverrides':{s['id']:list(s['sc']) for s in segments}}
with sync_playwright() as p:
    browser=p.chromium.launch()
    for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
        ctx=browser.new_context(viewport=size,service_workers='allow',has_touch=size['width']<500,is_mobile=size['width']<500,accept_downloads=True)
        ctx.add_init_script("""if(!localStorage.getItem(%s)){localStorage.setItem(%s,%s);localStorage.setItem(%s,'true');}"""%(json.dumps(OLD),json.dumps(OLD),json.dumps(json.dumps(fixture,ensure_ascii=False)),json.dumps(OLD+'-onboarded')))
        ctx.route('https://raw.githubusercontent.com/alexamies/chinesenotes.com/**/data/cnotes_zh_en_dict.tsv',lambda route:route.fulfill(status=302,headers={'location':'http://127.0.0.1:8768/dictionary.tsv','access-control-allow-origin':'*'}))
        page=ctx.new_page();page.set_default_timeout(30000)
        errors=[];page.on('pageerror',lambda e:errors.append(str(e)))
        b=lambda n:page.get_by_role('button',name=n,exact=True)
        card=lambda:page.get_by_role('region',name='Contextual reader lookup')
        fb=lambda:page.get_by_role('region',name='Private reader feedback')
        cb=lambda n:card().get_by_role('button',name=n,exact=True)
        fbtn=lambda n:fb().get_by_role('button',name=n,exact=True)
        db=lambda:page.evaluate("(k)=>JSON.parse(localStorage.getItem(k)||'{\"records\":{}}')",KEY)
        def clickchar(line,offset):
            loc=page.locator('[data-segment-id="pilot-line-'+str(line)+'"][data-source-start="'+str(offset)+'"]')
            expect(loc).to_be_visible()
            if size['width']<500:loc.tap()
            else:loc.press('Enter')
            expect(card()).to_be_visible()
            return loc
        def ready():
            expect(card().get_by_text(re.compile(r'^Offline analysis ready'))).to_be_visible(timeout=30000)
            return float(re.search(r'([\d.]+) ms',card().get_by_text(re.compile(r'^Offline analysis ready')).inner_text()).group(1))
        def close():cb('Close lookup card').click()
        def feedback(layer):
            if not fb().is_visible():cb('Right / Wrong · feedback').click()
            fb().get_by_label('Feedback layer').select_option(layer)
        def edit():
            summary=fb().get_by_text('Correct this result',exact=True)
            if not summary.evaluate('(n)=>n.parentElement.open'):summary.click()
        def open_fixture():
            expect(page.get_by_text('Ranker acceptance dialogue and prose',exact=True)).to_be_visible()
            if not page.locator('[data-segment-id="pilot-line-0"][data-source-start="2"]').is_visible():
                page.get_by_text('Ranker acceptance dialogue and prose',exact=True).click()
        page.goto(URL)
        expect(b('Classical Desk')).to_be_visible(timeout=30000)
        expect(page.get_by_text('Chinese reference setup complete.',exact=False)).to_be_visible(timeout=120000)
        b('Classical Desk').click();expect(card()).to_have_count(0)
        b('Archive and preferences').click();b('Install or repair offline shell').click()
        page.wait_for_function("navigator.serviceWorker.controller?.scriptURL.endsWith('/classical-preview/contextual-ranker-test/offline-worker.js')",timeout=30000)
        b('Mandarin reader').click();open_fixture()
        ctx.set_offline(True);page.reload(wait_until='domcontentloaded');open_fixture()
        first=clickchar(0,2)
        expect(card().get_by_text('Verb-following 了',exact=False).first).to_be_visible()
        card().get_by_label('Preview ranker').select_option('experimental');cold=ready()
        expect(card().get_by_text('Verb-following 了',exact=False).first).to_be_visible()
        close();expect(first).to_be_focused()
        clickchar(0,10);warm=ready()
        expect(card().get_by_text('Clause-final 了',exact=False).first).to_be_visible()
        cb('Explain this sentence').click();ready()
        expect(card().get_by_text('Other constructions in this sentence',exact=True)).to_be_visible()
        expect(card().get_by_text('Verb-following 了',exact=False).first).to_be_visible()
        expect(card().get_by_text('Clause-final 了',exact=False).first).to_be_visible()
        close()
        clickchar(1,texts[1].index('开'));ready()
        expect(card().get_by_text('Supported interpretation:',exact=False)).to_be_visible()
        expect(card().get_by_text('to drive; to operate',exact=False).first).to_be_visible()
        feedback('sense');fbtn('Right').click();fbtn('Right').click()
        expect(fb().get_by_text('Already recorded for this occurrence.',exact=True)).to_be_visible()
        record=list(db()['records'].values())[0];assert len(record['judgments']['sense'])==1
        edit();fb().get_by_label('Feedback replacement').select_option('cn-3715');fbtn('Save correction').click()
        expect(card().get_by_text('Your correction:',exact=False).first).to_be_visible()
        close();page.reload(wait_until='domcontentloaded');open_fixture()
        clickchar(1,texts[1].index('开'));ready()
        expect(card().get_by_text('Your correction:',exact=False).first).to_be_visible()
        feedback('sense');fbtn('Undo feedback').click()
        expect(card().get_by_text('Supported interpretation:',exact=False)).to_be_visible()
        fbtn('Wrong').click();expect(card().get_by_text('Result rejected or missing; no alternative promoted.',exact=False)).to_be_visible()
        fbtn('Undo feedback').click();close()
        clickchar(0,2);ready();feedback('grammar');edit()
        fb().get_by_label('Feedback replacement').select_option('use-le-change');fbtn('Save correction').click()
        expect(fb().get_by_text('Your correction',exact=False).first).to_be_visible()
        expect(cb('Practise this pattern')).to_have_count(0)
        fbtn('Undo feedback').click();close()
        clickchar(2,1);ready();feedback('boundary');edit()
        fb().get_by_label('Exact correction text').fill('银行');fbtn('Save correction').click()
        expect(fbtn('Use corrected boundary')).to_be_visible()
        close();page.reload(wait_until='domcontentloaded');open_fixture()
        clickchar(2,1);ready();feedback('boundary');fbtn('Use corrected boundary').click();ready()
        expect(card().get_by_text('银行',exact=True).first).to_be_visible();close()
        clickchar(3,texts[3].index('便'));ready()
        expect(card().get_by_text('Ordinary dictionary lookup',exact=False)).to_be_visible()
        feedback('sense');fbtn('Flag missing entry').click()
        expect(fb().get_by_text('Missing entry recorded; no alternative promoted.',exact=True)).to_be_visible()
        with page.expect_download() as download:fbtn('Export feedback metadata').click()
        export=json.loads(download.value.path().read_text());assert export['passageTextIncluded'] is False
        for r in export['records']:assert 'source' not in r and 'documentId' not in r and 'term' not in r
        close()
        clickchar(4,texts[4].index('了'));ready()
        expect(card().get_by_text('Ambiguous — context needed.',exact=False).first).to_be_visible()
        expect(cb('Practise this pattern')).to_have_count(0);close()
        clickchar(5,texts[5].index('了'));ready()
        expect(card().get_by_text('Verb-following 了',exact=False)).to_have_count(0);close()
        clickchar(6,texts[6].index('借'));ready()
        expect(card().get_by_text('Supported interpretation:',exact=False)).to_be_visible();close()
        assert not errors,errors
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth+1')
        print('PILOT_BROWSER '+json.dumps({'viewport':size,'coldWorkerMs':cold,'warmWorkerMs':warm,'offline':True,'feedbackReloadUndo':True,'grammarBoundaryMissingExport':True,'repeatedLe':True,'ordinaryFallback':True}),flush=True)
        ctx.close()
    browser.close()
server.shutdown()

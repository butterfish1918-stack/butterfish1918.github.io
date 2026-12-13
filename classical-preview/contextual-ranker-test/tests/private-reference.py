"""Private dictionary layer is local and independently removable."""
from playwright.sync_api import sync_playwright, expect
import json
KEY='contextual-ranker-test-athenaeum-v1'
fixture={'format':'athenaeum-private-reference','schema':1,'packId':'classical-chinese-reference','entries':[{'id':'private-test-1','kind':'dictionary','term':'本','reading':'běn','meaning':'Root; basis. Test fixture only.','example':'','translation':'','source':'Test source edition','locator':'p. 13'}]}
with sync_playwright() as p:
    browser=p.chromium.launch()
    for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
        ctx=browser.new_context(viewport=size,service_workers='allow')
        ctx.add_init_script("localStorage.setItem('contextual-ranker-test-language-packs-v1-automatic','off')")
        page=ctx.new_page()
        requests=[]
        page.on('request',lambda r:requests.append(r.url))
        b=lambda name:page.get_by_role('button',name=name,exact=True)
        saved=lambda:page.evaluate("(k)=>JSON.parse(localStorage.getItem(k))",KEY)
        page.goto('http://127.0.0.1:8767/classical-preview/contextual-ranker-test/')
        expect(b('Classical Desk')).to_be_visible(timeout=30000)
        b('Classical Desk').click()
        b('Archive and preferences').click()
        b('Install or repair offline shell').click()
        page.wait_for_function("navigator.serviceWorker.controller?.scriptURL.endsWith('/classical-preview/contextual-ranker-test/offline-worker.js')",timeout=30000)
        b('Manage packs').click()
        page.get_by_text('Private dictionary and grammar sources',exact=True).click()
        expect(b('Import private reference')).to_be_disabled()
        ctx.set_offline(True)
        def choose(value):
            page.get_by_label('Private reference JSON').set_input_files({'name':'private.json','mimeType':'application/json','buffer':json.dumps(value,ensure_ascii=False).encode()})
        choose(fixture)
        b('Import private reference').click()
        expect(page.get_by_text('Private reference imported. Files never left this device.',exact=True)).to_be_visible()
        page.get_by_label('Search reference').fill('本')
        b('本 — běn · Private edition').click()
        expect(page.get_by_text('Root; basis. Test fixture only.',exact=True)).to_be_visible()
        expect(page.get_by_text('Test source edition · p. 13',exact=True)).to_be_visible()
        page.get_by_label('Personal reference note').fill('Private note')
        b('Queue reference review').click()
        before=saved()
        choose({'format':'invalid'})
        b('Replace private reference').click()
        expect(page.get_by_text('Private import failed. Previous data retained.',exact=False)).to_be_visible()
        assert saved()==before
        b('Remove private reference').click()
        expect(page.get_by_text('Review paused — pack unavailable. Progress retained.',exact=True)).to_be_visible()
        assert saved()==before
        choose(fixture)
        b('Import private reference').click()
        expect(page.get_by_text('Private reference imported. Files never left this device.',exact=True)).to_be_visible()
        b('Reveal reference answer').click()
        expect(page.get_by_text('Root; basis. Test fixture only.',exact=True)).to_be_visible()
        assert saved()==before
        page.reload(wait_until='domcontentloaded')
        b('Classical Desk').click()
        b('Manage packs').click()
        b('本 — Review queued').click()
        expect(page.get_by_label('Personal reference note')).to_have_value('Private note')
        b('Reveal reference answer').click()
        expect(page.get_by_text('Root; basis. Test fixture only.',exact=True)).to_be_visible()
        assert not any('cnotes_zh_en_dict.tsv' in u or ('/packs/' in u and 'context-evidence' not in u) for u in requests)
        ctx.close()
        print('Private reference: offline import, validation, removal, reimport, reload and personal archive passed',size,flush=True)
    browser.close()

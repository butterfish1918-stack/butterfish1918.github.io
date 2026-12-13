"""Optional reference pack acceptance."""
from playwright.sync_api import sync_playwright, expect
KEY='classical-preview-athenaeum-v1'
with sync_playwright() as p:
    browser=p.chromium.launch()
    for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
        ctx=browser.new_context(viewport=size,service_workers='allow')
        page=ctx.new_page()
        requests=[]
        page.on('request',lambda r:requests.append(r.url))
        b=lambda name:page.get_by_role('button',name=name,exact=True)
        saved=lambda:page.evaluate("(k)=>JSON.parse(localStorage.getItem(k))",KEY)
        page.goto('http://127.0.0.1:8767/classical-preview/')
        expect(b('Classical Desk')).to_be_visible(timeout=30000)
        b('Classical Desk').click()
        b('Archive and preferences').click()
        b('Install or repair offline shell').click()
        page.wait_for_function("navigator.serviceWorker.controller?.scriptURL.endsWith('/classical-preview/offline-worker.js')",timeout=30000)
        b('Manage packs').click()
        expect(page.get_by_role('heading',name='Manage packs')).to_be_visible()
        expect(b('Install')).to_be_enabled()
        assert not any('/packs/' in u for u in requests)
        b('Install').click()
        expect(page.get_by_text('Pack installed successfully.',exact=True)).to_be_visible()
        expect(page.get_by_text('Available offline',exact=True)).to_be_visible()
        ctx.set_offline(True)
        page.reload(wait_until='domcontentloaded')
        expect(b('Classical Desk')).to_be_visible(timeout=30000)
        b('Classical Desk').click()
        b('Manage packs').click()
        page.get_by_label('Search reference').fill('之')
        b('之 — zhī').click()
        expect(page.get_by_text('Object pronoun; linking particle; verb meaning go to. Determine its role from syntax.',exact=True)).to_be_visible()
        page.get_by_label('Reference type').select_option('grammar')
        page.get_by_label('Search reference').fill('conditional')
        b('若…則… — Conditional consequence').click()
        expect(page.get_by_text('If one does not study, one will not know.',exact=False)).to_be_visible()
        page.get_by_label('Personal reference note').fill('Keep my grammar note')
        page.get_by_label('Saved personal example').fill('若讀則知')
        b('Save reference note').click()
        b('Queue reference review').click()
        before=saved()
        b('Remove download').click()
        expect(page.get_by_text('Download removed. Personal notes, examples and review history retained.',exact=True)).to_be_visible()
        expect(page.get_by_text('Review paused — pack unavailable. Progress retained.',exact=True)).to_be_visible()
        expect(b('Reveal reference answer')).to_have_count(0)
        assert saved()==before
        assert page.evaluate("async()=>{const c=await caches.open('classical-preview-shell-v11-packs');return (await c.keys()).length}")==7
        ctx.set_offline(False)
        b('Install').click()
        expect(page.get_by_text('Pack installed successfully.',exact=True)).to_be_visible()
        assert saved()==before
        b('Reveal reference answer').click()
        expect(page.get_by_text('If one does not study, one will not know.',exact=False)).to_be_visible()
        expect(page.get_by_label('Personal reference note')).to_have_value('Keep my grammar note')
        expect(page.get_by_label('Saved personal example')).to_have_value('若讀則知')
        b('Recall successful').click()
        expect(page.get_by_text('Review scheduled · 1 review events',exact=True)).to_be_visible()
        before=saved()
        page.route('**/packs/*.json',lambda route:route.fulfill(status=200,body='{}',content_type='application/json'))
        b('Reinstall').click()
        expect(page.get_by_text('Installation failed. Previous download retained.',exact=False)).to_be_visible()
        assert saved()==before
        expect(page.get_by_text('Installed version: 1.0.0',exact=False)).to_be_visible()
        page.unroute('**/packs/*.json')
        # Cancel a pending replacement and verify the old download is still usable.
        held=[]
        page.route('**/packs/*.json',lambda route:held.append(route))
        b('Reinstall').click()
        expect(b('Cancel installation')).to_be_visible()
        b('Cancel installation').click()
        expect(page.get_by_text('Installation cancelled. Previous download retained.',exact=True)).to_be_visible()
        for route in held:
            try: route.abort()
            except Exception: pass
        page.unroute('**/packs/*.json')
        assert saved()==before
        b('Remove download').click()
        expect(page.get_by_text('Review paused — pack unavailable. Progress retained.',exact=True)).to_be_visible()
        assert saved()==before
        b('Install').click()
        expect(page.get_by_text('Pack installed successfully.',exact=True)).to_be_visible()
        expect(page.get_by_text('Review scheduled · 1 review events',exact=True)).to_be_visible()
        assert saved()==before
        assert page.evaluate('document.documentElement.scrollWidth <= innerWidth + 1')
        ctx.close()
        print('Optional pack: lazy download, offline lookup, preservation, removal, reinstall and failed update passed',size,flush=True)
    browser.close()

"""Offline study acceptance tests for the existing isolated preview."""
from playwright.sync_api import sync_playwright, expect
import json, pathlib, re
KEY = 'contextual-ranker-test-athenaeum-v1'
READY = 'Ready for offline study — local material only.'
MISSING = 'Offline shell not ready. Install while connected.'
with sync_playwright() as p:
    browser=p.chromium.launch()
    for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
        pc=browser.new_context(viewport=size,accept_downloads=True,service_workers='allow')
        pc.add_init_script("localStorage.setItem('contextual-ranker-test-language-packs-v1-automatic','off')")
        pp=pc.new_page()
        errors=[]
        requested=[]
        pp.on('pageerror',lambda err: errors.append(str(err)))
        pp.on('request',lambda req: requested.append(req.url))
        pb=lambda n:pp.get_by_role('button',name=n,exact=True)
        saved=lambda:pp.evaluate("(key)=>JSON.parse(localStorage.getItem(key))",KEY)
        def state(label,value):
            avail=pp.get_by_label('Offline study availability',exact=True)
            expect(avail.locator('dt').filter(has_text=re.compile('^'+label+'$')).locator('xpath=following-sibling::dd[1]')).to_have_text(value)
        def restore(raw):
            pp.get_by_label('Backup JSON',exact=True).fill(raw)
            pb('Validate backup').click()
            expect(pp.get_by_text('Backup validated. No changes have been made.',exact=True)).to_be_visible()
            pp.get_by_role('checkbox',name='Replace the current Classical archive with this backup.').check()
            pb('Restore validated archive').click()
        pp.goto('http://127.0.0.1:8767/classical-preview/contextual-ranker-test/')
        expect(pb('Classical Desk')).to_be_visible(timeout=30000)
        pb('Classical Desk').click()
        pp.get_by_label('Your initial reading',exact=True).fill('Offline study first reading')
        pb('Offline availability').click()
        expect(pp.get_by_text(MISSING,exact=True)).to_be_visible()
        expect(pp.get_by_text(READY,exact=True)).to_have_count(0)
        pb('Archive and preferences').click()
        pb('Install or repair offline shell').click()
        pp.wait_for_function("navigator.serviceWorker.controller?.scriptURL.endsWith('/classical-preview/contextual-ranker-test/offline-worker.js')",timeout=30000)
        pb('Check offline status').click()
        expect(pp.get_by_text('Offline shell ready.',exact=True)).to_be_visible(timeout=30000)
        pb('Guided reading').click()
        pin=pb('Pin for offline study')
        pin.focus()
        pp.keyboard.press('Enter')
        expect(pb('Unpin offline study')).to_have_attribute('aria-pressed','true')
        expect(pp.get_by_text(READY,exact=True)).to_be_visible()
        for label,value in [('Text','Available offline'),('Notes','Available offline'),('Exercises','Available offline'),('Audio','Not verified'),('External scans and sources','Needs connection')]:
            state(label,value)
        expect(pb('Reveal Editorial punctuation / clause breaks')).to_have_count(0)
        pc.set_offline(True)
        pp.reload(wait_until='domcontentloaded')
        expect(pb('Classical Desk')).to_be_visible(timeout=30000)
        pb('Classical Desk').click()
        pp.get_by_text('Pinned offline study (1)',exact=True).click()
        pb('Open pin: A question of penal reform').click()
        expect(pp.get_by_label('Your initial reading',exact=True)).to_have_value('Offline study first reading')
        pb('Offline availability').click()
        expect(pp.get_by_text(READY,exact=True)).to_be_visible()
        expect(pb('Reveal Editorial punctuation / clause breaks')).to_have_count(0)
        pb('Record unaided reading').click()
        pb('Reveal Editorial punctuation / clause breaks').click()
        expect(pp.get_by_text('若以省併繁文之故，竟除虛擬死罪之條，則不獨情法不得其平……',exact=True)).to_be_visible()
        pc.set_offline(False)
        assert pp.evaluate("""async()=>{const c=await caches.open('contextual-ranker-test-shell-v17-contextual-ranker');const u=new URL('./vendor/lucide.js',location.href).href;window.__studyAsset=await c.match(u);return await c.delete(u)}""")
        pb('Recheck offline availability').click()
        expect(pp.get_by_text(MISSING,exact=True)).to_be_visible()
        expect(pp.get_by_text(READY,exact=True)).to_have_count(0)
        pp.evaluate("""async()=>{const c=await caches.open('contextual-ranker-test-shell-v17-contextual-ranker');await c.put(new URL('./vendor/lucide.js',location.href).href,window.__studyAsset)}""")
        pb('Personal dossiers').click()
        pp.get_by_label('Dossier title',exact=True).fill('Offline evidence fixture')
        pp.get_by_label('Dossier research question',exact=True).fill('What remains local?')
        pb('Create personal dossier').click()
        for title,url in [('External scan','https://example.invalid/scan.pdf'),('Remote audio','https://example.invalid/reading.mp3')]:
            pp.get_by_text('Import a passage',exact=True).click()
            pp.get_by_label('Imported passage title',exact=True).fill(title)
            pp.get_by_label('Imported source title',exact=True).fill('Fixture source')
            pp.get_by_label('Imported source locator',exact=True).fill('1')
            pp.get_by_label('Imported source URL',exact=True).fill(url)
            pp.get_by_label('Imported transcription',exact=True).fill('原文不變')
            pb('Add imported passage').click()
            pp.get_by_text('Import a passage',exact=True).click()
        pb('Personal research notes').click()
        pp.get_by_label('Personal note type',exact=True).select_option('Open question')
        pp.get_by_label('Personal research note',exact=True).fill('Preserve this note.')
        pb('Save personal research note').click()
        before=saved()
        pb('Pin for offline study').click()
        expect(pp.get_by_text(READY,exact=True)).to_be_visible()
        for label,value in [('Text','Available offline'),('Notes','Available offline'),('Exercises','Not available'),('Audio','Needs connection'),('External scans and sources','Needs connection')]:
            state(label,value)
        pinned=saved()
        assert {k:v for k,v in pinned.items() if k!='offlineStudyPins'}=={k:v for k,v in before.items() if k!='offlineStudyPins'}
        assert not any('example.invalid' in u for u in requested)
        assert pp.evaluate("async()=>{const c=await caches.open('contextual-ranker-test-shell-v17-contextual-ranker');return (await c.keys()).length;}")==11
        pb('Unpin offline study').click()
        assert saved()==before
        pb('Pin for offline study').click()
        pb('Archive and preferences').click()
        with pp.expect_download() as dl:
            pb('Download complete Classical backup (.json)').click()
        backup=pathlib.Path(dl.value.path()).read_text()
        assert json.loads(backup)['archive']==pinned
        restore(json.dumps(before))
        assert saved()==before
        restore(backup)
        assert saved()==pinned
        # Reload offline to test restoration and navigation in a fresh document.
        pc.set_offline(True)
        pp.reload(wait_until='domcontentloaded')
        expect(pb('Classical Desk')).to_be_visible(timeout=30000)
        pb('Classical Desk').click()
        summary=pp.get_by_text('Pinned offline study (2)',exact=True)
        if not summary.locator('xpath=..').evaluate('(el)=>el.open'):
            summary.click()
        pb('Open pin: Offline evidence fixture').click()
        expect(pp.get_by_role('heading',name='Offline evidence fixture',exact=True)).to_be_visible()
        pb('Personal research notes').click()
        expect(pp.get_by_text('Preserve this note.',exact=True)).to_be_visible()
        # A non-default historical reading must open again even after manual selection of another passage.
        pb('Historical library').click()
        pb('Organising famine relief · New').click()
        pb('Pin for offline study').click()
        expect(pp.get_by_text(READY,exact=True)).to_be_visible()
        summary=pp.get_by_text('Pinned offline study (3)',exact=True)
        if not summary.locator('xpath=..').evaluate('(el)=>el.open'):
            summary.click()
        pb('Open pin: Organising famine relief').click()
        expect(pp.get_by_role('heading',name='Organising famine relief',exact=True)).to_be_visible()
        pb('Trade and dependence · New').click()
        expect(pp.get_by_role('heading',name='Trade and dependence',exact=True)).to_be_visible()
        pb('Open pin: Organising famine relief').click()
        expect(pp.get_by_role('heading',name='Organising famine relief',exact=True)).to_be_visible()
        expect(pb('Reveal Editorial punctuation')).to_have_count(0)
        assert pp.evaluate('document.documentElement.scrollWidth <= innerWidth + 1')
        assert not errors,errors
        pc.set_offline(False)
        pc.close()
        print('Offline study: disconnected reopen, cold read, partial shell, external media, dossier and archive restore passed',size,flush=True)
    browser.close()

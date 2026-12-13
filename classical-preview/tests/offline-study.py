"""Offline study acceptance tests against the same static preview runner."""
from playwright.sync_api import sync_playwright, expect
import json, pathlib, re
KEY = 'classical-preview-athenaeum-v1'
def check_width(page):
    assert page.evaluate('document.documentElement.scrollWidth <= innerWidth + 1'), 'Page overflows viewport'
with sync_playwright() as p:
    browser=p.chromium.launch()
    # Offline study: same archive, same worker, no external downloads.
    for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
        pc=browser.new_context(viewport=size,accept_downloads=True,service_workers='allow')
        pp=pc.new_page()
        errors=[]
        pp.on('pageerror',lambda err: errors.append(str(err)))
        requested=[]
        pp.on('request',lambda req: requested.append(req.url))
        pb=lambda n:pp.get_by_role('button',name=n,exact=True)
        pp.goto('http://127.0.0.1:8767/classical-preview/')
        expect(pb('Classical Desk')).to_be_visible(timeout=30000)
        pb('Classical Desk').click()
        pp.get_by_label('Your initial reading',exact=True).fill('Offline study first reading')
        pb('Offline availability').click()
        expect(pp.get_by_text('Offline shell not ready. Install while connected.',exact=True)).to_be_visible()
        expect(pp.get_by_text('Ready for offline study — local material only.',exact=True)).to_have_count(0)
        pb('Archive and preferences').click()
        pb('Install or repair offline shell').click()
        pp.wait_for_function("navigator.serviceWorker.controller?.scriptURL.endsWith('/classical-preview/offline-worker.js')",timeout=30000)
        pb('Check offline status').click()
        expect(pp.get_by_text('Offline shell ready.',exact=True)).to_be_visible(timeout=30000)
        pb('Guided reading').click()
        pin=pb('Pin for offline study')
        pin.focus()
        pp.keyboard.press('Enter')
        expect(pb('Unpin offline study')).to_have_attribute('aria-pressed','true')
        expect(pp.get_by_text('Ready for offline study — local material only.',exact=True)).to_be_visible()
        avail=pp.get_by_label('Offline study availability',exact=True)
        for label,value in [('Text','Available offline'),('Notes','Available offline'),('Exercises','Available offline'),('Audio','Not verified'),('External scans and sources','Needs connection')]:
            expect(avail.locator('dt').filter(has_text=re.compile('^'+label+'
    offline_context=browser.new_context(viewport={'width':1280,'height':900},accept_downloads=True,service_workers='allow')
    offline_page=offline_context.new_page()
    offline_page.goto('http://127.0.0.1:8767/classical-preview/')
    ob=lambda name: offline_page.get_by_role('button',name=name,exact=True)
    expect(ob('Classical Desk')).to_be_visible(timeout=30000)
    ob('Classical Desk').click()
    offline_page.get_by_label('Your initial reading',exact=True).fill('Offline retention test.')
    ob('Archive and preferences').click()
    ob('Install or repair offline shell').click()
    offline_page.wait_for_function("navigator.serviceWorker.controller?.scriptURL.endsWith('/classical-preview/offline-worker.js')",timeout=30000)
    ob('Check offline status').click()
    expect(offline_page.get_by_text('Offline shell ready.',exact=True)).to_be_visible(timeout=30000)
    assert offline_page.evaluate("async()=>{const r=await navigator.serviceWorker.getRegistration();return r.scope.endsWith('/classical-preview/');}")
    assert offline_page.evaluate("async()=>{const c=await caches.open('classical-preview-shell-v10-study');return (await c.keys()).length;}")==7
    offline_context.set_offline(True)
    offline_page.reload(wait_until='domcontentloaded')
    expect(ob('Classical Desk')).to_be_visible(timeout=30000)
    ob('Classical Desk').click()
    expect(offline_page.get_by_label('Your initial reading',exact=True)).to_have_value('Offline retention test.')
    ob('Scholarly reader').click()
    offline_page.get_by_label('Reader document',exact=True).select_option('maizhu-1730-extended')
    expect(offline_page.get_by_role('heading',name='Famine relief and repatriation',exact=True)).to_be_visible()
    ob('Archive and preferences').click()
    with offline_page.expect_download() as dl:
        ob('Download complete Classical backup (.json)').click()
    assert json.loads(pathlib.Path(dl.value.path()).read_text())['archive']['attempt']=='Offline retention test.'
    offline_context.set_offline(False)
    # Simulate a subsequent release on the real local HTTP server.
    worker_file=pathlib.Path('classical-preview/offline-worker.js')
    app_file=pathlib.Path('classical-preview/src/App.jsx')
    original_worker=worker_file.read_text()
    original_app=app_file.read_text()
    try:
        worker_file.write_text(original_worker.replace('classical-preview-shell-v10-study','classical-preview-shell-v10rc2-fixture'))
        app_file.write_text(original_app.replace('classical-preview-shell-v10-study','classical-preview-shell-v10rc2-fixture').replace('Classical Desk v1.0','Classical Desk v1.0.1 test fixture'))
        ob('Check for offline update').click()
        offline_page.wait_for_function("async()=>!!(await navigator.serviceWorker.getRegistration()).waiting",timeout=30000)
        ob('Check offline status').click()
        expect(offline_page.get_by_text('Update cached. Close all Classical preview tabs and reopen to activate the new release.',exact=True)).to_be_visible(timeout=30000)
        assert offline_page.evaluate("async()=>await caches.has('classical-preview-shell-v10-study') and await caches.has('classical-preview-shell-v10rc2-fixture')".replace(' and ',' && '))
        offline_page.close()
        offline_page=offline_context.new_page()
        offline_page.goto('http://127.0.0.1:8767/classical-preview/')
        offline_page.wait_for_function("async()=>!(await navigator.serviceWorker.getRegistration()).waiting && await caches.has('classical-preview-shell-v10rc2-fixture') && !(await caches.has('classical-preview-shell-v10-study'))",timeout=30000)
        offline_context.set_offline(True)
        offline_page.reload(wait_until='domcontentloaded')
        expect(ob('Classical Desk')).to_be_visible(timeout=30000)
        ob('Classical Desk').click()
        expect(offline_page.get_by_label('Your initial reading',exact=True)).to_have_value('Offline retention test.')
        ob('Archive and preferences').click()
        ob('Check offline status').click()
        expect(offline_page.get_by_text('Offline shell ready.',exact=True)).to_be_visible(timeout=30000)
        offline_context.set_offline(False)
    finally:
        worker_file.write_text(original_worker)
        app_file.write_text(original_app)
    print('v1.0 RC1 simulated upgrade, deferred activation, disconnected reload and data retention passed',flush=True)
    ob('Remove offline shell').click()
    expect(offline_page.get_by_text('Offline shell removed. Reload while online. Research data has not been changed.',exact=True)).to_be_visible(timeout=30000)
    assert offline_page.evaluate("(key)=>JSON.parse(localStorage.getItem(key)).attempt",KEY)=='Offline retention test.'
    assert not offline_page.evaluate("async()=> (await caches.keys()).some(k=>k.startsWith('classical-preview-shell-'))")
    offline_context.close()
    print('v0.9.1 scoped offline installation, disconnected reload, research access, backup and removal passed',flush=True)
    # Verify startup without access to the parent runtime path.
    prefix_context=browser.new_context(service_workers='block')
    prefix_page=prefix_context.new_page()
    pathlib.Path('butterfish1918.github.io').symlink_to('.',target_is_directory=True)
    prefix_page.route('**/butterfish1918.github.io/vendor/**',lambda route:route.abort())
    prefix_page.route('**/butterfish1918.github.io/icons/**',lambda route:route.abort())
    prefix_page.goto('http://127.0.0.1:8767/butterfish1918.github.io/classical-preview/?utm_source=chatgpt.com')
    expect(prefix_page.get_by_role('button',name='Classical Desk',exact=True)).to_be_visible(timeout=30000)
    assert prefix_page.evaluate("!!window.React && !!window.ReactDOM && !!window.Babel")
    prefix_page.get_by_role('button',name='Classical Desk',exact=True).click()
    expect(prefix_page.get_by_label('Your initial reading',exact=True)).to_be_visible()
    prefix_context.close()
    print('Production-path startup with isolated runtime and unavailable parent assets passed',flush=True)
    browser.close()
PY

owser:
n: ubuntu-latest
t-minutes: 10

es: actions/checkout@v4
es: actions/setup-python@v5
th:
python-version: "3.12"
n: |
pip install playwright
python -m playwright install --with-deps firefox webkit
me: Firefox and WebKit smoke checks
n: |
ln -s . butterfish1918.github.io
python -m http.server 8766 --bind 127.0.0.1 > /tmp/classical-cross-browser.log 2>&1 &
python - <<'PY'
from playwright.sync_api import sync_playwright, expect
import json, pathlib
KEY='classical-preview-athenaeum-v1'
with sync_playwright() as p:
    for engine in [p.firefox,p.webkit]:
        browser=engine.launch()
        for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
            context=browser.new_context(viewport=size,accept_downloads=True)
            page=context.new_page()
            errors=[]
            page.on('pageerror',lambda err: errors.append(str(err)))
            # Match deployed GitHub Pages path, with the parent application's assets unavailable.
            page.route('**/butterfish1918.github.io/vendor/**', lambda route: route.abort())
            page.route('**/butterfish1918.github.io/icons/**', lambda route: route.abort())
            page.goto('http://127.0.0.1:8766/butterfish1918.github.io/classical-preview/?utm_source=chatgpt.com')
            assert page.evaluate("!!window.React && !!window.ReactDOM && !!window.Babel")

            btn=lambda name: page.get_by_role('button',name=name,exact=True)
            expect(btn('Classical Desk')).to_be_visible(timeout=30000)
            btn('Classical Desk').click()
            page.get_by_label('Your initial reading',exact=True).fill('Cross-browser persistence check.')
            btn('Scholarly reader').click()
            page.get_by_label('Reader document',exact=True).select_option('maizhu-1730-extended')
            expect(page.get_by_role('heading',name='Famine relief and repatriation',exact=True)).to_be_visible()
            btn('Archive and preferences').click()
            with page.expect_download() as dl:
                btn('Download complete Classical backup (.json)').click()
            backup=pathlib.Path(dl.value.path()).read_text()
            assert json.loads(backup)['archive']['attempt']=='Cross-browser persistence check.'
            page.get_by_label('Backup JSON',exact=True).fill(backup)
            btn('Validate backup').click()
            expect(page.get_by_text('Backup validated. No changes have been made.',exact=True)).to_be_visible()
            page.reload()
            expect(btn('Classical Desk')).to_be_visible(timeout=30000)
            btn('Classical Desk').click()
            expect(page.get_by_label('Your initial reading',exact=True)).to_have_value('Cross-browser persistence check.')
            assert page.evaluate('document.documentElement.scrollWidth <= innerWidth+1')
            assert not errors,errors
            print(engine.name,size,'startup, reader, archive export/validation and persistence passed',flush=True)
            context.close()
        browser.close()
PY
('xpath=following-sibling::dd[1]')).to_have_text(value)
        expect(pb('Reveal Editorial punctuation / clause breaks')).to_have_count(0)
        pc.set_offline(True)
        pp.reload(wait_until='domcontentloaded')
        expect(pb('Classical Desk')).to_be_visible(timeout=30000)
        pb('Classical Desk').click()
        pp.get_by_text('Pinned offline study (1)',exact=True).click()
        pb('Open pin: A question of penal reform').click()
        expect(pp.get_by_label('Your initial reading',exact=True)).to_have_value('Offline study first reading')
        pb('Offline availability').click()
        expect(pp.get_by_text('Ready for offline study — local material only.',exact=True)).to_be_visible()
        expect(pb('Reveal Editorial punctuation / clause breaks')).to_have_count(0)
        pb('Record unaided reading').click()
        pb('Reveal Editorial punctuation / clause breaks').click()
        expect(pp.get_by_text('若以省併繁文之故，竟除虛擬死罪之條，則不獨情法不得其平……',exact=True)).to_be_visible()
        pc.set_offline(False)
        # Remove one required shell asset, not the archive; status must cease to be ready.
        assert pp.evaluate("""async()=>{const c=await caches.open('classical-preview-shell-v10-study');const u=new URL('./vendor/lucide.js',location.href).href;window.__studyAsset=await c.match(u);return await c.delete(u)}""")
        pb('Recheck offline availability').click()
        expect(pp.get_by_text('Offline shell not ready. Install while connected.',exact=True)).to_be_visible()
        expect(pp.get_by_text('Ready for offline study — local material only.',exact=True)).to_have_count(0)
        pp.evaluate("""async()=>{const c=await caches.open('classical-preview-shell-v10-study');await c.put(new URL('./vendor/lucide.js',location.href).href,window.__studyAsset)}""")
        # A personal dossier can contain transcriptions and external scan/audio links.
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
            # The details element remains open after adding.
            pp.get_by_text('Import a passage',exact=True).click()
        pb('Personal research notes').click()
        pp.get_by_label('Personal note type',exact=True).select_option('Open question')
        pp.get_by_label('Personal research note',exact=True).fill('Preserve this note.')
        pb('Save personal research note').click()
        before=pp.evaluate("(key)=>JSON.parse(localStorage.getItem(key))",KEY)
        pb('Pin for offline study').click()
        expect(pp.get_by_text('Ready for offline study — local material only.',exact=True)).to_be_visible()
        avail=pp.get_by_label('Offline study availability',exact=True)
        for label,value in [('Text','Available offline'),('Notes','Available offline'),('Exercises','Not available'),('Audio','Needs connection'),('External scans and sources','Needs connection')]:
            expect(avail.locator('dt').filter(has_text=re.compile('^'+label+'
    offline_context=browser.new_context(viewport={'width':1280,'height':900},accept_downloads=True,service_workers='allow')
    offline_page=offline_context.new_page()
    offline_page.goto('http://127.0.0.1:8767/classical-preview/')
    ob=lambda name: offline_page.get_by_role('button',name=name,exact=True)
    expect(ob('Classical Desk')).to_be_visible(timeout=30000)
    ob('Classical Desk').click()
    offline_page.get_by_label('Your initial reading',exact=True).fill('Offline retention test.')
    ob('Archive and preferences').click()
    ob('Install or repair offline shell').click()
    offline_page.wait_for_function("navigator.serviceWorker.controller?.scriptURL.endsWith('/classical-preview/offline-worker.js')",timeout=30000)
    ob('Check offline status').click()
    expect(offline_page.get_by_text('Offline shell ready.',exact=True)).to_be_visible(timeout=30000)
    assert offline_page.evaluate("async()=>{const r=await navigator.serviceWorker.getRegistration();return r.scope.endsWith('/classical-preview/');}")
    assert offline_page.evaluate("async()=>{const c=await caches.open('classical-preview-shell-v10-study');return (await c.keys()).length;}")==7
    offline_context.set_offline(True)
    offline_page.reload(wait_until='domcontentloaded')
    expect(ob('Classical Desk')).to_be_visible(timeout=30000)
    ob('Classical Desk').click()
    expect(offline_page.get_by_label('Your initial reading',exact=True)).to_have_value('Offline retention test.')
    ob('Scholarly reader').click()
    offline_page.get_by_label('Reader document',exact=True).select_option('maizhu-1730-extended')
    expect(offline_page.get_by_role('heading',name='Famine relief and repatriation',exact=True)).to_be_visible()
    ob('Archive and preferences').click()
    with offline_page.expect_download() as dl:
        ob('Download complete Classical backup (.json)').click()
    assert json.loads(pathlib.Path(dl.value.path()).read_text())['archive']['attempt']=='Offline retention test.'
    offline_context.set_offline(False)
    # Simulate a subsequent release on the real local HTTP server.
    worker_file=pathlib.Path('classical-preview/offline-worker.js')
    app_file=pathlib.Path('classical-preview/src/App.jsx')
    original_worker=worker_file.read_text()
    original_app=app_file.read_text()
    try:
        worker_file.write_text(original_worker.replace('classical-preview-shell-v10-study','classical-preview-shell-v10rc2-fixture'))
        app_file.write_text(original_app.replace('classical-preview-shell-v10-study','classical-preview-shell-v10rc2-fixture').replace('Classical Desk v1.0','Classical Desk v1.0.1 test fixture'))
        ob('Check for offline update').click()
        offline_page.wait_for_function("async()=>!!(await navigator.serviceWorker.getRegistration()).waiting",timeout=30000)
        ob('Check offline status').click()
        expect(offline_page.get_by_text('Update cached. Close all Classical preview tabs and reopen to activate the new release.',exact=True)).to_be_visible(timeout=30000)
        assert offline_page.evaluate("async()=>await caches.has('classical-preview-shell-v10-study') and await caches.has('classical-preview-shell-v10rc2-fixture')".replace(' and ',' && '))
        offline_page.close()
        offline_page=offline_context.new_page()
        offline_page.goto('http://127.0.0.1:8767/classical-preview/')
        offline_page.wait_for_function("async()=>!(await navigator.serviceWorker.getRegistration()).waiting && await caches.has('classical-preview-shell-v10rc2-fixture') && !(await caches.has('classical-preview-shell-v10-study'))",timeout=30000)
        offline_context.set_offline(True)
        offline_page.reload(wait_until='domcontentloaded')
        expect(ob('Classical Desk')).to_be_visible(timeout=30000)
        ob('Classical Desk').click()
        expect(offline_page.get_by_label('Your initial reading',exact=True)).to_have_value('Offline retention test.')
        ob('Archive and preferences').click()
        ob('Check offline status').click()
        expect(offline_page.get_by_text('Offline shell ready.',exact=True)).to_be_visible(timeout=30000)
        offline_context.set_offline(False)
    finally:
        worker_file.write_text(original_worker)
        app_file.write_text(original_app)
    print('v1.0 RC1 simulated upgrade, deferred activation, disconnected reload and data retention passed',flush=True)
    ob('Remove offline shell').click()
    expect(offline_page.get_by_text('Offline shell removed. Reload while online. Research data has not been changed.',exact=True)).to_be_visible(timeout=30000)
    assert offline_page.evaluate("(key)=>JSON.parse(localStorage.getItem(key)).attempt",KEY)=='Offline retention test.'
    assert not offline_page.evaluate("async()=> (await caches.keys()).some(k=>k.startsWith('classical-preview-shell-'))")
    offline_context.close()
    print('v0.9.1 scoped offline installation, disconnected reload, research access, backup and removal passed',flush=True)
    # Verify startup without access to the parent runtime path.
    prefix_context=browser.new_context(service_workers='block')
    prefix_page=prefix_context.new_page()
    pathlib.Path('butterfish1918.github.io').symlink_to('.',target_is_directory=True)
    prefix_page.route('**/butterfish1918.github.io/vendor/**',lambda route:route.abort())
    prefix_page.route('**/butterfish1918.github.io/icons/**',lambda route:route.abort())
    prefix_page.goto('http://127.0.0.1:8767/butterfish1918.github.io/classical-preview/?utm_source=chatgpt.com')
    expect(prefix_page.get_by_role('button',name='Classical Desk',exact=True)).to_be_visible(timeout=30000)
    assert prefix_page.evaluate("!!window.React && !!window.ReactDOM && !!window.Babel")
    prefix_page.get_by_role('button',name='Classical Desk',exact=True).click()
    expect(prefix_page.get_by_label('Your initial reading',exact=True)).to_be_visible()
    prefix_context.close()
    print('Production-path startup with isolated runtime and unavailable parent assets passed',flush=True)
    browser.close()
PY

owser:
n: ubuntu-latest
t-minutes: 10

es: actions/checkout@v4
es: actions/setup-python@v5
th:
python-version: "3.12"
n: |
pip install playwright
python -m playwright install --with-deps firefox webkit
me: Firefox and WebKit smoke checks
n: |
ln -s . butterfish1918.github.io
python -m http.server 8766 --bind 127.0.0.1 > /tmp/classical-cross-browser.log 2>&1 &
python - <<'PY'
from playwright.sync_api import sync_playwright, expect
import json, pathlib
KEY='classical-preview-athenaeum-v1'
with sync_playwright() as p:
    for engine in [p.firefox,p.webkit]:
        browser=engine.launch()
        for size in [{'width':1280,'height':900},{'width':390,'height':844}]:
            context=browser.new_context(viewport=size,accept_downloads=True)
            page=context.new_page()
            errors=[]
            page.on('pageerror',lambda err: errors.append(str(err)))
            # Match deployed GitHub Pages path, with the parent application's assets unavailable.
            page.route('**/butterfish1918.github.io/vendor/**', lambda route: route.abort())
            page.route('**/butterfish1918.github.io/icons/**', lambda route: route.abort())
            page.goto('http://127.0.0.1:8766/butterfish1918.github.io/classical-preview/?utm_source=chatgpt.com')
            assert page.evaluate("!!window.React && !!window.ReactDOM && !!window.Babel")

            btn=lambda name: page.get_by_role('button',name=name,exact=True)
            expect(btn('Classical Desk')).to_be_visible(timeout=30000)
            btn('Classical Desk').click()
            page.get_by_label('Your initial reading',exact=True).fill('Cross-browser persistence check.')
            btn('Scholarly reader').click()
            page.get_by_label('Reader document',exact=True).select_option('maizhu-1730-extended')
            expect(page.get_by_role('heading',name='Famine relief and repatriation',exact=True)).to_be_visible()
            btn('Archive and preferences').click()
            with page.expect_download() as dl:
                btn('Download complete Classical backup (.json)').click()
            backup=pathlib.Path(dl.value.path()).read_text()
            assert json.loads(backup)['archive']['attempt']=='Cross-browser persistence check.'
            page.get_by_label('Backup JSON',exact=True).fill(backup)
            btn('Validate backup').click()
            expect(page.get_by_text('Backup validated. No changes have been made.',exact=True)).to_be_visible()
            page.reload()
            expect(btn('Classical Desk')).to_be_visible(timeout=30000)
            btn('Classical Desk').click()
            expect(page.get_by_label('Your initial reading',exact=True)).to_have_value('Cross-browser persistence check.')
            assert page.evaluate('document.documentElement.scrollWidth <= innerWidth+1')
            assert not errors,errors
            print(engine.name,size,'startup, reader, archive export/validation and persistence passed',flush=True)
            context.close()
        browser.close()
PY
('xpath=following-sibling::dd[1]')).to_have_text(value)
        pinned=pp.evaluate("(key)=>JSON.parse(localStorage.getItem(key))",KEY)
        assert {k:v for k,v in pinned.items() if k!='offlineStudyPins'}=={k:v for k,v in before.items() if k!='offlineStudyPins'}
        assert not any('example.invalid' in u for u in requested)
        assert pp.evaluate("async()=>{const c=await caches.open('classical-preview-shell-v10-study');return (await c.keys()).length;}")==7
        pb('Unpin offline study').click()
        assert pp.evaluate("(key)=>JSON.parse(localStorage.getItem(key))",KEY)==before
        pb('Pin for offline study').click()
        pb('Archive and preferences').click()
        with pp.expect_download() as dl:
            pb('Download complete Classical backup (.json)').click()
        backup=pathlib.Path(dl.value.path()).read_text()
        assert json.loads(backup)['archive']==pinned
        pp.get_by_label('Backup JSON',exact=True).fill(json.dumps(before))
        pb('Validate backup').click()
        pp.get_by_role('checkbox',name='Replace the current Classical archive with this backup.').check()
        pb('Restore validated archive').click()
        assert pp.evaluate("(key)=>JSON.parse(localStorage.getItem(key))",KEY)==before
        pp.get_by_label('Backup JSON',exact=True).fill(backup)
        pb('Validate backup').click()
        pp.get_by_role('checkbox',name='Replace the current Classical archive with this backup.').check()
        pb('Restore validated archive').click()
        assert pp.evaluate("(key)=>JSON.parse(localStorage.getItem(key))",KEY)==pinned
        pp.get_by_text('Pinned offline study (2)',exact=True).click()
        pb('Open pin: Offline evidence fixture').click()
        expect(pp.get_by_role('heading',name='Offline evidence fixture',exact=True)).to_be_visible()
        pb('Personal research notes').click()
        expect(pp.get_by_text('Preserve this note.',exact=True)).to_be_visible()
        check_width(pp)
        assert not errors,errors
        pc.close()
        print('Offline study: shell, keyboard pin, disconnected reopen, cold read, partial shell, external media, dossier and archive restore passed',size,flush=True)
    browser.close()

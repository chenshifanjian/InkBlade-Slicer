"""Exercise the installed adapter against a delayed vendor sidebar, offline."""
from pathlib import Path
from playwright.sync_api import sync_playwright
import shutil

adapter = Path(__file__).resolve().parents[1] / 'resources/web/snap-status.js'
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=shutil.which('chromium'))
    p = browser.new_page()
    p.route('**/*', lambda route: route.fulfill(content_type='text/html', body='<body></body>'))
    p.goto('http://127.0.0.1/web/flutter_web/device_control')
    p.evaluate(adapter.read_text())
    p.wait_for_function('document.querySelector("iframe").contentDocument?.body')
    frame = p.locator('iframe')
    p.frames[-1].evaluate("""document.body.innerHTML='<flt-semantics flt-tappable aria-label="U1" style="position:absolute;top:0;left:0;width:226px;height:98px"></flt-semantics>'""")
    positions = p.evaluate("""() => new Promise(resolve => {
      const f = document.querySelector('iframe'), seen = new Set();
      const start = performance.now();
      function tick() {
        const style = getComputedStyle(f);
        if (style.visibility === 'visible' && Number(style.opacity) > 0) seen.add(f.getBoundingClientRect().left);
        if (performance.now()-start > 1200) resolve([...seen]); else requestAnimationFrame(tick);
      }
      tick();
    })""")
    assert positions == [-227], positions
    assert not p.locator('#snap-picker').is_disabled()
    print('PASS visible offsets:', positions)
    browser.close()

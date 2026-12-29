"""Offline Flashforge dashboard regression. No vendor or printer connection."""
from pathlib import Path
import ast
import shutil
from playwright.sync_api import sync_playwright, expect

source = Path(__file__).resolve().parents[1] / 'multicloud/flash_control.py'
html = next(ast.literal_eval(n.value) for n in ast.parse(source.read_text()).body
            if isinstance(n, ast.Assign) and getattr(n.targets[0], 'id', '') == 'HTML')
with sync_playwright() as pw:
    browser = pw.chromium.launch(executable_path=shutil.which('chromium'))
    p = browser.new_page()
    calls = []
    state = dict(ok=True, device=dict(id='22', name='AD5X', online=True), detail=dict(status='printing', jobID='new',progress=43,nozzleTemps=[211],platformCurTemperature=60))

    def respond(route):
        req = route.request
        if req.method == 'POST':
            calls.append(req.post_data_json)
            route.fulfill(json={'ok':False})
        elif req.url.endswith('/api/status?device=22'):
            route.fulfill(json=state)
        elif req.url.endswith('/?device=22'):
            route.fulfill(body=html, content_type='text/html; charset=utf-8')
        else:
            route.abort()

    p.route('**/*', respond)
    p.goto('http://127.0.0.1/?device=22')
    expect(p.locator('#pause')).to_be_enabled()
    expect(p.locator('progress')).to_have_attribute('value','43',timeout=1200)
    expect(p.locator('#nozzle')).to_contain_text('211')
    expect(p.locator('#resume')).to_be_disabled()
    p.locator('#cancel').click()  # browser dismisses confirm by default
    assert not calls
    state['ok'] = False
    p.locator('#refresh').click()
    expect(p.locator('#err')).not_to_be_empty()
    expect(p.locator('.actions button:enabled')).to_have_count(1)
    expect(p.locator('#job')).to_have_text('--')
    state['ok'] = True
    state['detail']['status'] = 'paused'
    p.locator('#refresh').click()
    expect(p.locator('#resume')).to_be_enabled()
    p.locator('#resume').click()
    expect(p.locator('#err')).to_contain_text('未确认执行')
    assert calls == [{'device':'22','job':'new','cmd':'resume'}]
    browser.close()
    print('PASS: selected device, task state, cancel dismissal, refresh failure, recovery, command binding')

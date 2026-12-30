from pathlib import Path
from playwright.sync_api import sync_playwright
import shutil
src = Path(__file__).resolve().parents[1]/'src/slic3r/Cloud/Providers/Bambu/UI/MakerAction.hpp'
assert src.exists(), 'missing detail action'
script=src.read_text().split('R"ACTION(')[1].split(')ACTION"')[0]
with sync_playwright() as pw:
    browser=pw.chromium.launch(executable_path=shutil.which('chromium'))
    for count in [1,0,2]:
        page=browser.new_page()
        page.route('**/*',lambda route: route.fulfill(content_type='text/html; charset=utf-8',body='<select><option>0.2</option><option selected>0.12</option></select><div><span class="primaryButton"><span>在 Bambu Studio 中打开</span></span><div class="icon-box">▼</div></div><script>window.results=[]; window.opens=0;document.querySelector(\'.primaryButton\').onclick=()=>results.push(\'external\');document.querySelector(\'.icon-box\').onclick=()=>{opens++;setTimeout(()=>{const menu=document.createElement(\'div\');document.body.append(menu);for(let t of [...Array(window.n).fill(\'下载 3MF\'),\'下载 STL/CAD 文件\']){const el=document.createElement(\'div\');el.innerText=t;el.onclick=()=>results.push(t+document.querySelector(\'select\').value);menu.append(el)}},80)}</script>'))
        page.add_init_script(script)
        page.goto('https://makerworld.com.cn/zh/models/1')
        page.evaluate('(n)=>window.n=n', count)
        page.get_by_text('下载并打开',exact=True).click(timeout=3000)
        if count==1:
            page.wait_for_function('results.length===1', timeout=3000)
            assert page.evaluate('results')==['下载 3MF0.12']
        else:
            page.locator('#orca-download-notice').wait_for(timeout=4000)
            assert page.evaluate('results')==[]
        assert page.evaluate('opens')==1
        page.locator('.icon-box').click()
        assert page.evaluate('opens')==2
        page.close()
    page=browser.new_page()
    page.route('**/*',lambda route: route.fulfill(content_type='text/html; charset=utf-8',body='<a href="/zh/models/723-test?other=1"><span>card</span></a><button>下载并打开</button>'))
    page.add_init_script(script)
    page.goto('https://makerworld.com.cn/zh/studio/webview')
    page.locator('a span').click()
    assert page.url=='https://makerworld.com.cn/zh/studio/webview?modelid=723',page.url
    page.evaluate("window.sent=[];document.addEventListener('click',e=>{if(e.target.download){e.preventDefault();sent.push(e.target.href)}},true)")
    def send(url):
        page.evaluate('(url)=>window.wx.postMessage(JSON.stringify({command:"makerworld_model_open",model:{url:encodeURIComponent(url)}}))',url)
    good='https://makerworld.com.cn/files/example.3mf'
    send(good)
    assert page.evaluate('sent')==[]
    page.get_by_text('下载并打开').click()
    send('https://makerworld.com.cn.example.org/wrong.3mf')
    send(good);send(good)
    assert page.evaluate('sent')==[good]
    page.close()
    # A real host receives the selected cross-origin URI instead of an ignored <a download>.
    page=browser.new_page()
    page.route('**/*',lambda route: route.fulfill(content_type='text/html; charset=utf-8',body='<button><span>下载并打开</span></button>'))
    page.add_init_script('window.handoffs=[];window.webkit={messageHandlers:{orcaMaker:{postMessage:s=>handoffs.push(s)}}};'+script)
    page.goto('https://makerworld.com.cn/zh/studio/webview?modelid=723')
    url='https://makerworld.bblmw.cn/files/profile-2.3mf?part=2%2B4&plate=3'
    def post(value):
        page.evaluate('(v)=>window.wx.postMessage(JSON.stringify({command:"makerworld_model_open",model:{url:encodeURIComponent(v)}}))',value)
    post(url)
    assert not page.evaluate('handoffs')
    page.locator('button span').click()
    assert page.evaluate('handoffs')==['begin'], 'click did not arm the native handoff'
    post('https://makerworld.com.cn.other.invalid/file.3mf')
    post(url);post(url)
    assert page.evaluate('handoffs')==['begin','file:'+url], 'host must get exactly the selected URL once'
    assert page.url.endswith('modelid=723')
    page.close()
    # In WebKit the normal page must work without any exposed native channel.
    page=browser.new_page()
    page.route('**/*',lambda route: route.fulfill(content_type='text/html; charset=utf-8',body='<button><span>下载并打开</span></button>'))
    page.add_init_script(script)
    page.goto('https://makerworld.com.cn/zh/studio/webview?modelid=723')
    page.evaluate("window.files=[];document.addEventListener('click',e=>{if(e.target.download)e.preventDefault()},true);document.addEventListener('orca:maker-file', e=>files.push(e.detail));")
    page.evaluate('document.querySelector("button").click()');post(url)
    assert page.evaluate('files')==[]
    page.locator('button span').click()
    post(url+'&name=chosen.3mf');post(url)
    assert page.evaluate('files')==[url], 'isolated world did not receive a clean profile URL'
    page.close()
    for variant in ('spaced','webkit','raw'):
        page=browser.new_page()
        page.route('**/*',lambda r: r.fulfill(content_type='text/html; charset=utf-8',body='<button>下载并打开</button>'))
        page.add_init_script(script)
        page.goto('https://makerworld.com.cn/zh/studio/webview?modelid=723')
        page.evaluate("window.files=[];document.addEventListener('orca:maker-file', e=>{e.preventDefault();files.push(e.detail)})")
        page.locator('button').click()
        page.evaluate("""([kind,url])=>{
            const transport=kind==='webkit'?window.webkit?.messageHandlers?.wx:window.wx;
            const value=kind==='raw'?url:encodeURIComponent(url+(kind==='spaced'?'&name=Demo A 0.2mm.3mf':''));
            transport?.postMessage(JSON.stringify({command:'makerworld_model_open',model:{url:value}}));
        }""", [variant,url])
        assert page.evaluate('files')==[url], variant + ': expected exact profile URL once'
        page.close()
    # A rejected callback needs a precise stage, not a later generic timeout.
    page=browser.new_page()
    page.route('**/*',lambda r:r.fulfill(content_type='text/html; charset=utf-8',body='<button>下载并打开</button>'))
    page.add_init_script(script)
    page.goto('https://makerworld.com.cn/zh/studio/webview?modelid=723')
    page.evaluate("window.steps=[];document.addEventListener('orca:maker-stage',e=>steps.push(e.detail));document.addEventListener('orca:maker-file',e=>e.preventDefault())")
    post(url)
    assert page.evaluate('steps')==[]
    page.locator('button').click()
    post('https://other.invalid/a.3mf?query=private')
    assert page.evaluate('steps').count('untrusted')==1, 'no reason reported for discarded callback'
    post(url)
    assert page.evaluate('steps').count('accepted')==1
    assert all(s.isascii() and s.isalpha() for s in page.evaluate('steps'))
    page.close()
    browser.close()
print('PASS selected profile, separate arrow, missing and ambiguous actions')
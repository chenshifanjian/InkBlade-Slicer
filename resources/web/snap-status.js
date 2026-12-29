// SPDX-License-Identifier: AGPL-3.0-only
// Flutter draws both columns on one canvas. Resize the actual viewport and use
// its accessibility actions rather than replaying pointer coordinates.
(() => {
  if (window !== top || location.hostname !== '127.0.0.1' ||
      location.pathname !== '/web/flutter_web/device_control' || document.getElementById('snap-picker')) return;
  const wanted = new URLSearchParams(location.hash.slice(1)).get('orca');
  const bar = document.createElement('header');
  bar.style.cssText = 'position:fixed;inset:0 0 auto;height:44px;display:flex;align-items:center;padding:0 16px;gap:14px;z-index:10000;border-bottom:1px solid #414448;font:14px sans-serif;background:#212326;color:#ddd';
  const button = document.createElement('button');
  button.id = 'snap-picker';
  button.style.cssText = 'font:600 14px sans-serif;background:#303335;color:white;border:1px solid #58605f;border-radius:6px;height:30px;padding:0 14px;cursor:pointer';
  button.textContent = '快造 · 连接中…';
  button.disabled = true;
  const menu = document.createElement('section');
  menu.style.cssText = 'position:absolute;top:40px;left:16px;min-width:210px;max-height:55vh;overflow:auto;padding:6px;border:1px solid #555;border-radius:8px;background:#26292a;box-shadow:0 8px 20px #0006';
  menu.hidden = true;
  const hint = document.createElement('span');
  bar.append(button, hint, menu);
  const frame = document.createElement('iframe');
  frame.title = '快造控制区';
  frame.style.cssText = 'position:fixed;top:45px;left:-263px;width:calc(100% + 263px);height:calc(100% - 45px);border:0;background:#202020;opacity:0;pointer-events:none';
  const url = new URL(location.href);
  url.hash = '';
  frame.src = url.href;
  // Keep Flutter rendering at full size, but never expose its unpositioned rail.
  document.documentElement.style.backgroundColor = '#202020';
  frame.inert = true;
  document.body.append(frame,bar);
  function reveal() {
    frame.inert = false;
    frame.style.pointerEvents = 'auto';
    frame.style.opacity = '1';
  }
  const fallback = setTimeout(() => {
    // Unknown vendor layout: keep the original selector accessible.
    frame.style.left = '0px';
    frame.style.width = '100%';
    button.textContent = '快造';
    reveal();
  }, 12000);
  const style = document.createElement('style');
  style.textContent = 'body>flutter-view,body>flt-glass-pane{display:none!important}body{overflow:hidden!important}';
  document.head.append(style);
  let picker, auto = true, busy = false;
  const name = el => (el?.getAttribute('aria-label') || '').trim();
  const wait = ms => new Promise(resolve => setTimeout(resolve,ms));
  function close() { menu.hidden = true; button.setAttribute('aria-expanded','false'); }
  async function open(target) {
    if (!picker || busy) return;
    if (!menu.hidden) return close();
    busy = true;
    try {
      picker.click();
      const doc = frame.contentDocument;
      let options = [], backdrop;
      for (let i=0;i<25;i++) {
        await wait(60);
        const actions = [...doc.querySelectorAll('flt-semantics[flt-tappable]')];
        backdrop = actions.find(e=>e.role==='button' && e.offsetWidth>=frame.clientWidth-2 && e.offsetHeight>=frame.clientHeight-2);
        options = actions.filter(e=>e!==picker && e.getAttribute('role')==='group' && name(e) && e.offsetHeight>=38 && e.offsetWidth<240 && e.getBoundingClientRect().left<260);
        if (backdrop && options.length) break;
      }
      if (!backdrop || !options.length) {
        backdrop?.click();
        hint.textContent = '未取得设备列表，请重试';
        return;
      }
      const matches = options.filter(e=>name(e)===target);
      if (target && matches.length===1) { matches[0].click(); return; }
      menu.replaceChildren();
      const dismiss = () => { if (backdrop.isConnected) backdrop.click(); close(); };
      menu.dismiss = dismiss;
      for (const option of options) {
        const item = document.createElement('button');
        item.textContent = (name(option)===name(picker)?'✓  ':'') + name(option);
        item.style.cssText = 'display:block;width:100%;text-align:left;padding:10px 12px;border:0;border-radius:4px;color:#eee;background:#303536;cursor:pointer';
        item.onclick = () => { if (option.isConnected) option.click(); close(); };
        menu.append(item);
      }
      menu.hidden = false;
      button.setAttribute('aria-expanded','true');
      menu.firstChild.focus();
    } finally { busy=false; }
  }
  button.onclick=()=>menu.hidden ? open(null) : menu.dismiss();
  document.addEventListener('keydown',e=>{if(e.key==='Escape' && !menu.hidden) menu.dismiss();});
  document.addEventListener('pointerdown',e=>{if(!menu.hidden && !bar.contains(e.target)) menu.dismiss();});
  window.addEventListener('blur',()=>{if (!menu.hidden) menu.dismiss();});
  setInterval(()=>{
    const doc=frame.contentDocument;
    if (!doc) return;
    doc.querySelector('flt-semantics-placeholder')?.click();
    const next=[...doc.querySelectorAll('flt-semantics[flt-tappable]')].find(e=>{
      const b=e.getBoundingClientRect();return b.x===0 && b.y===0 && b.width>150 && b.width<400 && b.height>65 && b.height<130;
    });
    if (!next) return;
    picker=next;
    const shift=Math.round(next.getBoundingClientRect().width)+1;
    if(frame.style.left!==`-${shift}px`){frame.style.left=`-${shift}px`;frame.style.width=`calc(100% + ${shift}px)`;}
    if (button.disabled) {
      clearTimeout(fallback);
      requestAnimationFrame(() => requestAnimationFrame(reveal));
    }
    button.disabled=false;
    const label=(name(next)||'选择快造设备')+'  ▾';
    if(button.textContent!==label)button.textContent=label;
    if (auto) {
      auto=false;
      if(wanted && name(next)!==wanted) open(wanted);
    }
    if (wanted && name(next)===wanted) hint.textContent='';
  },350);
})();

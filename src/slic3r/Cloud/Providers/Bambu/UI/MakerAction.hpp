// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
namespace Slic3r::GUI {
// The native handler lives only in this top-frame WebKit world. Never export it to page JS.
inline constexpr char maker_relay[] = R"RELAY((() => {
 if (window !== top || !['https://makerworld.com.cn','https://makerworld.com'].includes(location.origin)) return;
 const native = window.webkit.messageHandlers.orcaMaker;
 const catalog = () => /^\/zh\/studio\/webview(?:\/search)?\/?$/.test(location.pathname);
 let pending;
 function clear(){if(pending)clearTimeout(pending.timer);pending=null;}
 window.addEventListener('pagehide', clear);
 window.addEventListener('click',ev=>{
  const b=ev.target.closest?.('button,[role=button],.primaryButton');
  if(!ev.isTrusted || !catalog() || !b || b.dataset.orcaDownload || !b.getClientRects().length ||
     b.closest('[hidden],[aria-hidden=true],[disabled],[aria-disabled=true]') ||
     !/^(下载并打开|Download (?:and|&) Open)$/i.test(b.innerText.replace(/\s+/g,' ').trim()))return;
  if(pending && pending.page===location.href)return;
  clear();pending={page:location.href,timer:setTimeout(()=>{clear();native.postMessage('timeout');},20000)};
  native.postMessage('begin');
 }, true);
 // Only closed-set status codes cross this boundary; never forward page text.
 document.addEventListener('orca:maker-stage',ev=>{
  if(pending && catalog() && pending.page===location.href &&
     ['wx','webkit','open','accepted','untrusted','invalid','login','other'].includes(ev.detail))
   native.postMessage('stage:'+ev.detail);
 },true);
 document.addEventListener('orca:maker-file',ev=>{
  ev.preventDefault(); // never navigate this view to a CDN link
  if(!pending || pending.page!==location.href || !catalog() || typeof ev.detail!=='string' || ev.detail.length>16384)return;
  clear();native.postMessage('file:'+ev.detail);
 },true);
})();)RELAY";
inline constexpr char maker_action[] = R"ACTION((() => {
 if (window !== top || !['https://makerworld.com.cn','https://makerworld.com'].includes(location.origin) || window.orcaMakerAction) return;
 window.orcaMakerAction=true;
 const visible=e=>e.getClientRects().length && getComputedStyle(e).visibility==='visible' && !e.closest('[hidden],[aria-hidden=true],[disabled],[aria-disabled=true]');
 window.addEventListener('click',event=>{
  if(event.button!==0 || event.metaKey || event.ctrlKey || event.shiftKey || event.altKey)return;
  const a=event.target.closest?.('a[href]');
  if(!a || a.origin!==location.origin || !/^\/zh\/studio\/webview(?:\/search)?\/?$/.test(location.pathname))return;
  const id=a.pathname.match(/^\/zh\/models\/([1-9]\d{0,15})(?:-|\/|$)/)?.[1];
  if(!id)return;
  event.preventDefault();event.stopImmediatePropagation();
  location.assign('/zh/studio/webview?modelid='+id);
 },true);
 // The site reports the selected profile with makerworld_model_open. A cross-site
 // anchor cannot force a WebKit download. Prefer the dedicated pane-only sink.
 const catalog=()=>/^\/zh\/studio\/webview(?:\/search)?\/?$/.test(location.pathname);
 const host=window.webkit?.messageHandlers?.orcaMaker;
 const allowedFile=url=>url.protocol==='https:' && !url.port && !url.username && !url.password &&
   /(^|\.)(makerworld\.com(\.cn)?|bambulab\.(cn|com)|bblmw\.(com|cn))$/.test(url.hostname);
 if(catalog()){
  let pending=null;
  const reset=()=>{if(pending)clearTimeout(pending.timeout);pending=null;};
  window.addEventListener('pagehide',reset);
  window.addEventListener('click',ev=>{
   const button=ev.target.closest?.('button,[role=button],.primaryButton');
   if(!ev.isTrusted || !catalog() || !button || !visible(button) || button.dataset.orcaDownload ||
      !/^(下载并打开|Download (?:and|&) Open)$/i.test(button.innerText.replace(/\s+/g,' ').trim()))return;
   if(pending && pending.page===location.href){ev.preventDefault();ev.stopImmediatePropagation();return;}
   reset();
   pending={page:location.href,timeout:setTimeout(()=>{
    reset();host?.postMessage('timeout');
    if(catalog())notice('没有收到 3MF，请检查登录或验证提示后重试');
   },20000)};
   host?.postMessage('begin');
   notice('正在请求所选打印配置…');
  },true);
  const stage=detail=>document.dispatchEvent(new CustomEvent('orca:maker-stage',{detail}));
  function receive(raw,channel='wx'){
   if(!pending || !catalog() || pending.page!==location.href)return;
   stage(channel);
   try{
    if(typeof raw==='string' && raw.length>65536)throw Error();
    const data=typeof raw==='string'?JSON.parse(raw):raw;
    if(data?.command!=='makerworld_model_open'){
     stage(data?.command==='homepage_login_or_register'?'login':'other');return;
    }
    stage('open');
    const value=data.model?.url;
    if(typeof value!=='string'||!value.length||value.length>16384)throw Error();
    const decoded=/^https:\/\//i.test(value)?value:decodeURIComponent(value);
    // The display name is not part of the signed URL. It can contain spaces.
    const link=decoded.replace(/&name=[^&#\r\n]*\.3mf$/i,'');
    if(/[\x00-\x20\\\x7f]/.test(link))throw Error();
    const url=new URL(link);
    if(!allowedFile(url)){stage('untrusted');return notice('下载来源不受支持，请在网页版下载 3MF');}
    stage('accepted');reset();
    if(host){host.postMessage('file:'+url.href);return;}
    const request=new CustomEvent('orca:maker-file',{detail:url.href,cancelable:true});
    if(!document.dispatchEvent(request))return;
    const a=document.createElement('a');a.href=url.href;a.download='MakerWorld.3mf';
    a.rel='noreferrer';document.body.append(a);a.click();a.remove();
    notice('已请求下载，如未开始请使用网页版');
   }catch{stage('invalid');notice('无法识别下载信息，请使用网页版');}
  }
  // Both spellings feed the same page-only receiver. Never expose a native
  // handler or the homepage command dispatcher here.
  window.wx={postMessage:raw=>receive(raw,'wx')};
  try {
   const webkit=window.webkit ??= {};
   const handlers=webkit.messageHandlers ??= {};
   if(!handlers.wx)handlers.wx={postMessage:raw=>receive(raw,'webkit')};
  } catch {} // Some engines expose a read-only handler table.
 }
 const original=/^(在\s*Bambu Studio\s*中打开|Open in Bambu Studio)$/i;
 const label='下载并打开';
 function update(){
  for(const b of document.querySelectorAll('.primaryButton')){
   if(!original.test(b.textContent.trim()) || !b.nextElementSibling?.matches('.icon-box')) continue;
   const text=[...b.querySelectorAll('span')].find(x=>!x.children.length && original.test(x.textContent.trim()));
   if(text){text.textContent=label;b.dataset.orcaDownload='1';}
  }
 }
 let queued=false, busy=false;
 new MutationObserver(()=>{if(!queued){queued=true;requestAnimationFrame(()=>{queued=false;update()})}}).observe(document,{subtree:true,childList:true,characterData:true});
 update();
 function notice(msg){
  document.getElementById('orca-download-notice')?.remove();
  const n=document.createElement('div');n.id='orca-download-notice';n.setAttribute('role','status');n.textContent=msg;
  n.style.cssText='position:fixed;bottom:12%;left:50%;transform:translateX(-50%);padding:12px 20px;background:#263238;color:white;border-radius:8px;z-index:2147483647;pointer-events:none';
  document.body.append(n);setTimeout(()=>n.remove(),3500);
 }
 function choices(){
  return [...document.querySelectorAll('div,span,button,li,[role=menuitem]')].filter(x=>x.childElementCount===0 && /^(下载|Download)\s*3MF$/i.test(x.textContent.trim()) && visible(x) && /STL|CAD/i.test(x.parentElement.innerText));
 }
 window.addEventListener('click',event=>{
  const b=event.target.closest?.('.primaryButton[data-orca-download]');
  if(!b || b.textContent.trim()!==label) return;
  event.preventDefault();event.stopImmediatePropagation();
  if(busy || !visible(b))return;
  const arrow=b.nextElementSibling;
  if(!arrow?.matches('.icon-box') || !visible(arrow))return notice('请使用右侧菜单下载 3MF');
  busy=true;
  const start=location.href;
  let tries=0;
  if(!choices().length)arrow.click();
  const timer=setInterval(()=>{
   if(!b.isConnected || location.href!==start){clearInterval(timer);busy=false;return;}
   const items=choices();
   if(!items.length && ++tries<30)return;
   clearInterval(timer);
   if(items.length!==1){busy=false;notice('无法确定 3MF 选项，请在右侧菜单手动选择');return;}
   items[0].click();notice('已选择下载 3MF，请按网站提示操作');setTimeout(()=>busy=false,1800);
  },60);
 },true);
})();)ACTION";
}
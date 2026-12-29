#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
"""Local FlashForge control dashboard for OrcaSlicer MultiCloud.

The dashboard is served only on 127.0.0.1. It reads the same vendor session as
the native pane and uses the vendored ffcloud client for cloud reads and MQTT
commands. No credentials are put in the URL or the HTML.
"""
from __future__ import annotations

import fcntl
import json
import os
from pathlib import Path
import socket
import sys
import threading
from urllib.parse import parse_qs, urlsplit
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

BASE = Path(__file__).resolve().parent
VENDOR = BASE / "vendor"
sys.path.insert(0, str(VENDOR))

DATA = Path.home() / ".config/OrcaSlicer-MultiCloud"
SESSION = DATA / "flashforge_session.json"
STATE = DATA / "flash_control.json"
LOCK = DATA / "flash_control.lock"
CONF = Path.home() / ".config/ffcloud/credentials.json"
LIB_DIR = Path(os.environ.get("FLASHFORGE_LIB_DIR", "/home/xiake/AppImages/flash-studio-1.7.9"))
FLASH_LIB = DATA / "flash_lib"
FLASH_LIB.mkdir(parents=True, exist_ok=True)
for src, name in ((LIB_DIR / "bin/libFlashNetwork.so", "libFlashNetwork.so"),
                  (LIB_DIR / "resources/data/FLASHNETWORK9.DAT", "FLASHNETWORK9.DAT")):
    dst = FLASH_LIB / name
    if src.is_file() and not dst.exists():
        try:
            dst.symlink_to(src)
        except OSError:
            pass
os.environ["FFCLOUD_LIB_DIR"] = str(FLASH_LIB)

from ffcloud.cloud import Cloud, CloudError  # noqa: E402
from ffcloud import netlib as N  # noqa: E402


def _load_session() -> dict:
    try:
        return json.loads(SESSION.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return {}


def _sync_session(cloud: Cloud) -> None:
    """Keep the native pane's session in step with ffcloud's refresh token."""
    try:
        token = cloud.access_token()
    except CloudError:
        return
    try:
        session = _load_session()
        conf = json.loads(CONF.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return
    changed = False
    if conf.get("refresh_token") and conf["refresh_token"] != session.get("refresh_token"):
        session["refresh_token"] = conf["refresh_token"]
        changed = True
    if token and token != session.get("access_token"):
        session["access_token"] = token
        changed = True
    if changed:
        tmp = SESSION.with_suffix(".tmp")
        try:
            tmp.write_text(json.dumps(session), encoding="utf-8")
            os.replace(tmp, SESSION)
        except OSError:
            pass


def _cloud() -> Cloud:
    session = _load_session()
    if not session.get("refresh_token"):
        raise CloudError("闪铸云尚未登录")
    CONF.parent.mkdir(parents=True, exist_ok=True)
    CONF.write_text(json.dumps({"refresh_token": session["refresh_token"]}), encoding="utf-8")
    try:
        (Path(os.environ.get("XDG_RUNTIME_DIR") or Path.home() / ".cache") / "ffcloud-access.json").unlink()
    except OSError:
        pass
    cloud = Cloud("multicloud")
    _sync_session(cloud)
    return cloud


_requests = threading.Lock()


def _device(cloud: Cloud, target: str, allow_offline: bool = True):
    if not isinstance(target, str) or not target.strip():
        raise CloudError("请从我的设备重新选择打印机")
    matches = [d for d in cloud.devices() if d.get('deviceID') is not None and str(d['deviceID']) == target]
    if len(matches) != 1:
        raise CloudError("无法唯一确认所选设备")
    dev = matches[0]
    if not allow_offline and dev.get('lastMqttStatus') != 'online':
        raise CloudError("设备未确认在线")
    detail = cloud.detail(dev['deviceID'])
    if not isinstance(detail, dict) or not detail or str(detail.get('deviceID', target)) != target:
        raise CloudError("设备详情不匹配")
    return dev, detail


def status(target: str) -> dict:
    cloud = _cloud()
    dev, detail = _device(cloud, target)
    detail = {**detail, 'jobID': str(detail.get('jobID') or '')}
    return {
        "ok": True,
        "device": {
            "id": target,
            "name": dev.get("deviceName") or "闪铸打印机",
            "online": dev.get("lastMqttStatus") == "online",
        },
        "detail": detail,
    }


def command(cmd: str, target: str, expected_job: str) -> dict:
    if cmd not in {"pause", "resume", "cancel", "light_on", "light_off"}:
        raise CloudError("不支持的控制命令")
    cloud = _cloud()
    dev, detail = _device(cloud, target, allow_offline=False)
    topic = dev.get("gTopic")
    if not topic:
        raise CloudError("设备没有 MQTT 主题")
    if cmd in {"pause", "resume", "cancel"}:
        job = detail.get("jobID")
        if not job:
            raise CloudError("当前没有打印任务")
        if str(job) != expected_job:
            raise CloudError("打印任务已改变")
        state = str(detail.get('status', '')).lower()
        paused = state in ('pause', 'paused')
        printing = state in ('printing', 'running')
        if not {'pause': printing, 'resume': paused, 'cancel': paused or printing}[cmd]:
            raise CloudError("打印状态已改变")
        action = {"pause": b"pause", "resume": b"continue", "cancel": b"cancel"}[cmd]
        payload = N.S_job(str(job).encode(), action)
        kind = N.JOB
    else:
        payload = N.S_light(b"open" if cmd == "light_on" else b"close")
        kind = N.LIGHT
    with N.NetLib(cloud) as net:
        net.connect()
        net.send(kind, payload, topic)
    return {"ok": True, "message": "指令已发送，请以设备状态为准"}


HTML = r"""<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>闪铸云 · 设备状态</title>
<style>
:root{color-scheme:dark}*{box-sizing:border-box}body{margin:0;background:#1b1d21;color:#e8eaed;font:14px/1.5 system-ui,-apple-system,"Noto Sans CJK SC",sans-serif}
header{display:flex;align-items:center;gap:14px;padding:18px 22px;border-bottom:1px solid #33363c;background:#202329}
.dot{width:10px;height:10px;border-radius:50%;background:#6b7280}.dot.on{background:#34d399}.dot.off{background:#f87171}
h1{font-size:17px;margin:0;font-weight:600}.sub{color:#9aa1ac;font-size:12px}
main{padding:18px 22px;max-width:980px}.card{background:#22252b;border:1px solid #343841;border-radius:12px;padding:16px;margin-bottom:14px}
.grid{display:grid;grid-template-columns:repeat(auto-fit,minmax(150px,1fr));gap:12px}.k{color:#9aa1ac;font-size:12px}.v{font-size:18px;margin-top:2px}
button{background:#2d6cdf;color:#fff;border:0;border-radius:8px;padding:9px 14px;font:inherit;cursor:pointer}
button.sec{background:#343841}button.dan{background:#a33a3a}button:disabled{opacity:.45;cursor:not-allowed}
.actions{display:flex;flex-wrap:wrap;gap:10px;margin-top:12px}.err{color:#ffb4b4;min-height:20px;margin-top:10px}
pre{white-space:pre-wrap;word-break:break-word;color:#b9c0ca;font-size:12px;margin:0}
</style></head><body>
<header><span id="dot" class="dot"></span><div><h1 id="name">闪铸云</h1><div class="sub" id="state">正在核对设备…</div></div></header>
<main>
<div class="card"><div class="grid">
<div><div class="k">喷嘴</div><div class="v" id="nozzle">--</div></div>
<div><div class="k">热床</div><div class="v" id="bed">--</div></div>
<div><div class="k">进度</div><div class="v" id="progress">--</div></div>
<div><div class="k">任务</div><div class="v" id="job" style="font-size:13px">--</div></div>
</div></div>
<div class="card"><div class="actions">
<button disabled id="pause">暂停</button><button disabled id="resume" class="sec">继续</button><button disabled id="cancel" class="dan">停止</button>
<button disabled id="light" class="sec">灯</button><button id="refresh" class="sec">刷新</button>
</div><div class="err" id="err"></div></div>
<details class="card"><summary class="k">设备详情</summary><pre id="raw">--</pre></details>
</main>
<script>
const $=id=>document.getElementById(id);
const device=new URLSearchParams(location.search).get('device');
let busy=false,job='',expires=0;
function lock(){
  for(const id of ['light','pause','resume','cancel']) $(id).disabled=true;
  job=''; expires=0;
}
function stale(message){
  lock(); $('dot').className='dot off'; $('state').textContent='状态未确认 · 控制已锁定';
  for(const id of ['nozzle','bed','progress','job','raw']) $(id).textContent='--';
  $('err').textContent=message;
}
async function request(url,options={}){
  const controller=new AbortController(),timer=setTimeout(()=>controller.abort(),10000);
  try {
    const r=await fetch(url,{...options,signal:controller.signal,cache:'no-store'});
    const data=await r.json();
    if(!r.ok||!data.ok) throw new Error(data.error||'读取失败');
    return data;
  }finally{clearTimeout(timer);}
}
async function refresh(){
  if(busy || document.hidden) return;
  if(!device) return stale('请从我的设备重新选择打印机');
  busy=true; $('refresh').disabled=true;
  try{
    const j=await request('/api/status?device='+encodeURIComponent(device));
    const d=j.detail||{}, dev=j.device||{};
    if(dev.id!==device || document.hidden) throw new Error('请重新核对设备');
    lock();
    $('name').textContent=(dev.name||'闪铸云')+' · '+device.slice(-4);
    const state=String(d.status||'').toLowerCase();
    const paused=['pause','paused'].includes(state),printing=['printing','running'].includes(state);
    const label=paused?'已暂停':printing?'打印中':['ready','idle'].includes(state)?'空闲':state||'未知';
    $('state').textContent=(dev.online?'在线':'未确认在线')+' · '+label+' · '+new Date().toLocaleTimeString()+' 更新';
    $('dot').className='dot '+(dev.online?'on':'off');
    $('nozzle').textContent=((d.nozzleTemps&&d.nozzleTemps.length?d.nozzleTemps[0]:d.rightTemperature)??'--')+'°C';
    $('bed').textContent=(d.platformCurTemperature??'--')+'°C';
    $('progress').textContent=(d.progress!=null?Math.round(d.progress)+'%':'--');
    $('job').textContent=d.jobID||'--';
    $('raw').textContent=JSON.stringify(d,null,2);
    job=d.jobID||''; expires=Date.now()+12000;
    $('pause').disabled=!dev.online||!job||!printing;
    $('resume').disabled=!dev.online||!job||!paused;
    $('cancel').disabled=!dev.online||!job||!(paused||printing);
    $('light').disabled=!dev.online; $('light').textContent=(d.light==='open'?'关灯':'开灯');
    $('err').textContent='';
  }catch(e){stale('刷新失败，请检查连接并重试');}
  finally{busy=false; $('refresh').disabled=false;}
}
async function cmd(c){
  if(busy || document.hidden) return;
  if(c==='cancel'&&!confirm('停止 '+$('name').textContent+' 的任务 '+job+'？此操作不可撤销。')) return;
  if(Date.now()>=expires) return stale('状态已过期，请刷新');
  const body=JSON.stringify({cmd:c,device,job});
  busy=true; lock(); $('refresh').disabled=true; $('err').textContent='正在核对设备…';
  try{
    const j=await request('/api/cmd',{method:'POST',headers:{'content-type':'application/json'},body});
    $('err').textContent=j.message;
  }catch(e){stale('未确认执行，请核对设备，勿重复发送');}
  finally{busy=false; $('refresh').disabled=false;}
}
$('pause').onclick=()=>cmd('pause'); $('resume').onclick=()=>cmd('resume');
$('cancel').onclick=()=>cmd('cancel'); $('light').onclick=()=>cmd($('light').textContent==='关灯'?'light_off':'light_on');
$('refresh').onclick=refresh;
document.addEventListener('visibilitychange',()=>document.hidden?lock():refresh());
setInterval(()=>{if(expires && Date.now()>=expires) stale('状态已过期，请刷新');},500);
refresh(); setInterval(refresh,4000);
</script></body></html>"""


class Handler(BaseHTTPRequestHandler):
    server_version = "MultiCloudFlash/1.0"

    def _send(self, code: int, body: bytes, ctype: str) -> None:
        self.send_response(code)
        self.send_header("content-type", ctype)
        self.send_header("content-length", str(len(body)))
        self.send_header("cache-control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        url = urlsplit(self.path)
        if url.path in ("/", "/index.html"):
            self._send(200, HTML.encode(), "text/html; charset=utf-8")
        elif url.path == "/api/status":
            try:
                target, = parse_qs(url.query, keep_blank_values=True)['device']
                with _requests:
                    body = json.dumps(status(target), ensure_ascii=False).encode()
            except Exception:
                body = json.dumps({"ok": False, "error": "未能核实设备，请检查闪铸登录状态并重新选机"}).encode()
            self._send(200, body, "application/json; charset=utf-8")
        else:
            self._send(404, b"not found", "text/plain")

    def do_POST(self):
        if self.path != "/api/cmd":
            self._send(404, b"not found", "text/plain")
            return
        try:
            n = int(self.headers.get("content-length", "0"))
            if not 0 < n <= 4096 or self.headers.get_content_type() != 'application/json':
                raise ValueError()
            req = json.loads(self.rfile.read(n))
            if not _requests.acquire(blocking=False):
                raise CloudError('正在刷新')
            try:
                body = json.dumps(command(req['cmd'], req['device'], req['job']), ensure_ascii=False).encode()
            finally:
                _requests.release()
        except Exception:
            body = json.dumps({"ok": False, "error": "未确认执行，请刷新核对设备和任务，不要重复发送"}).encode()
        self._send(200, body, "application/json; charset=utf-8")

    def log_message(self, *args):
        pass


def serve() -> int:
    DATA.mkdir(parents=True, exist_ok=True)
    with LOCK.open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return 0
        httpd = ThreadingHTTPServer(("127.0.0.1", 0), Handler)
        port = httpd.server_address[1]
        STATE.write_text(json.dumps({"url": f"http://127.0.0.1:{port}/", "port": port}), encoding="utf-8")
        print(f"http://127.0.0.1:{port}/", flush=True)
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            pass
        finally:
            httpd.server_close()
    return 0


if __name__ == "__main__":
    if len(sys.argv) > 1 and sys.argv[1] == "--status":
        try:
            print(json.dumps(status(sys.argv[2]), ensure_ascii=False, indent=2))
        except Exception as e:
            print(json.dumps({"ok": False, "error": str(e)}, ensure_ascii=False))
            raise SystemExit(1)
    elif len(sys.argv) > 1 and sys.argv[1] == "--cmd":
        try:
            print(json.dumps(command(sys.argv[2], sys.argv[3], sys.argv[4]), ensure_ascii=False))
        except Exception as e:
            print(json.dumps({"ok": False, "error": str(e)}, ensure_ascii=False))
            raise SystemExit(1)
    else:
        raise SystemExit(serve())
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


def _device(cloud: Cloud, allow_offline: bool = True):
    devices = cloud.devices()
    if not devices:
        raise CloudError("账号下没有设备")
    # Prefer the AD5X; otherwise use the first device.
    dev = next((d for d in devices if "AD5X" in str(d.get("deviceName", ""))), devices[0])
    detail = cloud.detail(dev.get("deviceID"))
    if not allow_offline and dev.get("lastMqttStatus") not in (None, "online"):
        raise CloudError("设备离线")
    return dev, detail


def status() -> dict:
    cloud = _cloud()
    dev, detail = _device(cloud, allow_offline=True)
    return {
        "ok": True,
        "device": {
            "id": dev.get("deviceID"),
            "name": dev.get("deviceName") or "AD5X",
            "online": dev.get("lastMqttStatus") in (None, "online"),
            "topic": dev.get("gTopic"),
        },
        "detail": detail,
    }


def command(cmd: str) -> dict:
    if cmd not in {"pause", "resume", "cancel", "light_on", "light_off"}:
        raise CloudError("不支持的控制命令")
    cloud = _cloud()
    dev, detail = _device(cloud, allow_offline=False)
    topic = dev.get("gTopic")
    if not topic:
        raise CloudError("设备没有 MQTT 主题")
    if cmd in {"pause", "resume", "cancel"}:
        job = detail.get("jobID")
        if not job:
            raise CloudError("当前没有打印任务")
        action = {"pause": b"pause", "resume": b"continue", "cancel": b"cancel"}[cmd]
        payload = N.S_job(str(job).encode(), action)
        kind = N.JOB
    else:
        payload = N.S_light(b"open" if cmd == "light_on" else b"close")
        kind = N.LIGHT
    with N.NetLib(cloud) as net:
        net.connect()
        net.send(kind, payload, topic)
    return {"ok": True, "message": {"pause": "已暂停", "resume": "已继续", "cancel": "已取消",
                                    "light_on": "灯已开", "light_off": "灯已关"}[cmd]}


HTML = r"""<!doctype html>
<html lang="zh-CN"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>闪铸云 · AD5X</title>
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
<header><span id="dot" class="dot"></span><div><h1 id="name">AD5X</h1><div class="sub" id="state">连接中…</div></div></header>
<main>
<div class="card"><div class="grid">
<div><div class="k">喷嘴</div><div class="v" id="nozzle">--</div></div>
<div><div class="k">热床</div><div class="v" id="bed">--</div></div>
<div><div class="k">进度</div><div class="v" id="progress">--</div></div>
<div><div class="k">任务</div><div class="v" id="job" style="font-size:13px">--</div></div>
</div></div>
<div class="card"><div class="actions">
<button id="pause">暂停</button><button id="resume" class="sec">继续</button><button id="cancel" class="dan">停止</button>
<button id="light" class="sec">灯</button><button id="refresh" class="sec">刷新</button>
</div><div class="err" id="err"></div></div>
<div class="card"><div class="k">原始状态</div><pre id="raw">--</pre></div>
</main>
<script>
const $=id=>document.getElementById(id);
async function refresh(){
  try{
    const r=await fetch('/api/status'); const j=await r.json();
    if(!j.ok) throw new Error(j.error||'读取失败');
    const d=j.detail||{}, dev=j.device||{};
    $('name').textContent=dev.name||'AD5X';
    $('state').textContent=(dev.online?'在线':'离线')+' · '+(d.status||'未知');
    $('dot').className='dot '+(dev.online?'on':'off');
    $('nozzle').textContent=((d.nozzleTemps&&d.nozzleTemps.length?d.nozzleTemps[0]:d.rightTemperature)??'--')+'°C';
    $('bed').textContent=(d.platformCurTemperature??'--')+'°C';
    $('progress').textContent=(d.progress!=null?Math.round(d.progress)+'%':'--');
    $('job').textContent=d.jobID||'--';
    $('raw').textContent=JSON.stringify(d,null,2);
    $('pause').disabled=!dev.online||!d.jobID;
    $('resume').disabled=!dev.online||!d.jobID;
    $('cancel').disabled=!dev.online||!d.jobID;
    $('light').disabled=!dev.online; $('light').textContent=(d.light==='open'?'关灯':'开灯');
    $('err').textContent='';
  }catch(e){$('err').textContent=String(e.message||e);}
}
async function cmd(c){
  $('err').textContent='';
  try{const r=await fetch('/api/cmd',{method:'POST',headers:{'content-type':'application/json'},body:JSON.stringify({cmd:c})});
    const j=await r.json(); if(!j.ok) throw new Error(j.error||'命令失败'); await refresh();
  }catch(e){$('err').textContent=String(e.message||e);}
}
$('pause').onclick=()=>cmd('pause'); $('resume').onclick=()=>cmd('resume');
$('cancel').onclick=()=>cmd('cancel'); $('light').onclick=()=>cmd($('light').textContent==='关灯'?'light_off':'light_on');
$('refresh').onclick=refresh; refresh(); setInterval(refresh,4000);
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
        if self.path in ("/", "/index.html"):
            self._send(200, HTML.encode(), "text/html; charset=utf-8")
        elif self.path == "/api/status":
            try:
                body = json.dumps(status(), ensure_ascii=False).encode()
            except Exception as e:
                body = json.dumps({"ok": False, "error": str(e)}, ensure_ascii=False).encode()
            self._send(200, body, "application/json; charset=utf-8")
        else:
            self._send(404, b"not found", "text/plain")

    def do_POST(self):
        if self.path != "/api/cmd":
            self._send(404, b"not found", "text/plain")
            return
        try:
            n = int(self.headers.get("content-length", "0"))
            req = json.loads(self.rfile.read(n) or b"{}")
            body = json.dumps(command(str(req.get("cmd", ""))), ensure_ascii=False).encode()
        except Exception as e:
            body = json.dumps({"ok": False, "error": str(e)}, ensure_ascii=False).encode()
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
            print(json.dumps(status(), ensure_ascii=False, indent=2))
        except Exception as e:
            print(json.dumps({"ok": False, "error": str(e)}, ensure_ascii=False))
            raise SystemExit(1)
    elif len(sys.argv) > 1 and sys.argv[1] == "--cmd":
        try:
            print(json.dumps(command(sys.argv[2]), ensure_ascii=False))
        except Exception as e:
            print(json.dumps({"ok": False, "error": str(e)}, ensure_ascii=False))
            raise SystemExit(1)
    else:
        raise SystemExit(serve())
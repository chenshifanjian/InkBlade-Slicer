#!/usr/bin/env python3
"""Cold-start probe for makerworld.com.cn with the Maker pane's User-Agent.

Reproduces what a brand-new MakerWorld profile sees on its very first load:
ephemeral WebKit context (no cookies, no cache), the same engine, the same
BBL-Slicer UA suffix, the same landing path. Prints a JSON sample per round so
a challenge page can be told apart from the real catalog.
"""
import json
import sys

import gi

gi.require_version("Gtk", "3.0")
gi.require_version("WebKit2", "4.1")
from gi.repository import Gtk, WebKit2, GLib  # noqa: E402

url = sys.argv[1] if len(sys.argv) > 1 else "https://makerworld.com.cn/zh/studio/webview"
rounds = [int(x) for x in (sys.argv[2].split(",") if len(sys.argv) > 2 else ["15", "40"])]
suffix = sys.argv[3] if len(sys.argv) > 3 else "BBL-Slicer/v2.9.1.70 (light) BBL-Language/zh"

win = Gtk.OffscreenWindow()
ctx = WebKit2.WebContext.new_ephemeral()
view = WebKit2.WebView.new_with_context(ctx)
settings = view.get_settings()
stock = settings.get_user_agent()
agent = f"{stock} {suffix}"
settings.set_user_agent(agent)
win.add(view)
win.show_all()

print(json.dumps({"stock_ua": stock, "agent": agent}), flush=True)

samples = []


def sample(tag):
    def done(_view, result, _user_data=None):
        try:
            payload = _view.run_javascript_finish(result).get_js_value().to_string()
        except Exception as exc:  # noqa: BLE001
            payload = json.dumps({"error": str(exc)})
        samples.append({"tag": tag, **json.loads(payload)})
        print(json.dumps(samples[-1], ensure_ascii=False), flush=True)

    view.run_javascript(
        "JSON.stringify({url:location.href,title:document.title,"
        "text:(document.body?document.body.innerText:'').replace(/\\s+/g,' ').slice(0,240),"
        "blocked:!!document.querySelector('iframe[src*=challenge],#cf-challenge-running')})",
        None,
        done,
        None,
    )


def later(tag):
    def tick():
        sample(tag)
        return False

    GLib.timeout_add(1, tick)


def schedule():
    for seconds in rounds:
        GLib.timeout_add(seconds * 1000, lambda s=seconds: (later(f"t{s}s"), False)[1])
    GLib.timeout_add((max(rounds) + 3) * 1000, Gtk.main_quit)


def loaded(_view, event, _load=None):
    if event == WebKit2.LoadEvent.FINISHED:
        print(json.dumps({"loaded": view.get_uri()}), flush=True)


view.connect("load-changed", loaded)
view.load_uri(url)
GLib.timeout_add(500, schedule)
Gtk.main()
print(json.dumps({"samples": samples}, ensure_ascii=False))

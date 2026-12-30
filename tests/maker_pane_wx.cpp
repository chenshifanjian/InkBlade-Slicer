// SPDX-License-Identifier: AGPL-3.0-only
// Run with tests/maker_pane_wx.sh. No network requests, vendor plug-ins or real accounts.
#include <wx/wx.h>
#include "MakerPane.hpp"
#include <iostream>

// Stop only the last network boundary. All DOM events, named worlds and
// production wx/WebKit signal handlers before it are real.
static int handoffs = 0;
static WebKitWebView* receivedView = nullptr;
static std::string receivedFile;
extern "C" WebKitDownload* __wrap_webkit_web_view_download_uri(WebKitWebView* view, const gchar* uri) {
    ++handoffs;
    receivedView = view;
    receivedFile = uri ? uri : "";
    return nullptr;
}

using Slic3r::GUI::MakerPane;

// The real accessor folds in the running application's version, theme and language.
// The harness links no GUI_App, so it supplies the same shape and keeps the tag the
// page's host bridge is gated on.
wxString WebView::UserAgent()
{
    return "maker-harness WebKitGTK BBL-Slicer/v0.0.0 (light) BBL-Language/zh";
}
class PaneTest : public wxApp {
    wxFrame* frame = nullptr;
    wxWebView* view = nullptr;
    bool owner = true;
    int failures = 0;
    void check(bool ok, const char* label) {
        std::cout << (ok ? "PASS: " : "FAIL: ") << label << std::endl;
        failures += !ok;
    }
    bool permits(const wxString& url) {
        // Dispatch through the production handler, but never fetch the dummy URL.
        wxWebViewEvent ev(wxEVT_WEBVIEW_NAVIGATING, view->GetId(), url, wxEmptyString);
        ev.SetEventObject(view);
        ev.SetInt(1);
        return view->GetEventHandler()->ProcessEvent(ev) && ev.IsAllowed();
    }
    bool loadOffline(WebKitWebView* native, const char* html, const wxString& url) {
        struct Load { std::string url; bool done = false; } wait{url.ToStdString(wxConvUTF8)};
        auto handler = g_signal_connect(native, "load-changed", G_CALLBACK(+[](WebKitWebView* v, WebKitLoadEvent ev, gpointer data) {
            auto& load = *static_cast<Load*>(data);
            const char* uri = webkit_web_view_get_uri(v);
            if (ev == WEBKIT_LOAD_FINISHED && uri && load.url == uri) load.done = true;
        }), &wait);
        webkit_web_view_load_html(native, html, wait.url.c_str());
        wxStopWatch elapsed;
        while (elapsed.Time() < 7000 && !wait.done) { wxYield(); wxMilliSleep(10); }
        g_signal_handler_disconnect(native, handler);
        return wait.done && view->GetCurrentURL() == url && !view->IsBusy();
    }
    bool evaluates(const wxString& expression) {
        wxString value;
        return view->RunScript(expression, &value) && value == "yes";
    }
    std::string mode, root, account;
    void storage(WebKitWebView* native) {
        const bool expect = mode == "restore";
        const bool write = mode == "seed";
        auto* context = webkit_web_view_get_context(native);
        auto* manager = webkit_web_context_get_website_data_manager(context);
        const auto* path = webkit_website_data_manager_get_base_data_directory(manager);
        check(!webkit_web_view_is_ephemeral(native) && context != webkit_web_context_get_default(), "dedicated persistent web context");
        check(path && std::string(path).find(root + "/MakerWorldProfiles/") == 0 && std::string(path).find(account) == std::string::npos,
              "WebKit uses a private directory without the raw user ID");
        check(loadOffline(native, "<body>Offline preference test</body>", "https://makerworld.com.cn/zh/test"), "offline document loaded");
        if (write) {
            check(evaluates("(()=>{ localStorage.setItem('fixture-view','compact'); document.cookie='pref_grid=compact; Path=/; Max-Age=3600; Secure'; document.cookie='only_this_tab=1; Path=/; Secure'; return document.cookie.includes('only_this_tab=1')?'yes':'no'; })()"), "fixture writes a harmless preference and a session-only marker");
        }
        const bool stored = evaluates("document.cookie.split('; ').includes('pref_grid=compact')?'yes':'no'");
        const bool local = evaluates("localStorage.getItem('fixture-view')==='compact'?'yes':'no'");
        check(stored == (expect || write), "persistent preference matches profile and lifecycle");
        check(local == (expect || write), "local storage matches profile and lifecycle");
        if (!write) check(evaluates("!document.cookie.includes('only_this_tab=1')?'yes':'no'"), "session-only marker not restored");
        frame->Destroy();
    }
    void bridge(WebKitWebView* native) {
        const char* html = R"PAGE(<!doctype html><meta charset=utf-8>
          <select id=profile><option value=one>0.2</option><option value=two selected>0.12</option></select>
          <button style="position:fixed;left:20px;top:70px;width:240px;height:80px"><span style="display:block">下载并打开</span></button>
          <iframe srcdoc="<p>child</p>"></iframe>
          <script>
          window.trusted = 0;
          document.addEventListener('click', e=>{if(e.target.closest('a[download]'))e.preventDefault()},true);
          document.querySelector('button').onclick = event => {
            if (event.isTrusted) ++window.trusted;
            const url = 'https://makerworld.bblmw.cn/fixture/'+document.querySelector('select').value+'.3mf?plate=2%2B4&part=3';
            const reply = JSON.stringify({command:'makerworld_model_open',model:{url:encodeURIComponent(url)}});
            const send=window.sendModel || (s=>window.wx.postMessage(s));
            setTimeout(()=>{send(reply);send(reply)},700);
          };
          </script>)PAGE";
        check(loadOffline(native, html, "https://makerworld.com.cn/zh/studio/webview?modelid=723"), "local detail document in WebKit");
        check(evaluates("typeof window.wx?.postMessage==='function' && !window.webkit?.messageHandlers?.orcaMaker && !frames[0].webkit?.messageHandlers?.orcaMaker?'yes':'no'"), "isolated native sink not exposed to document or iframe");
        const char* agent = webkit_web_view_get_settings(native) ? webkit_settings_get_user_agent(webkit_web_view_get_settings(native)) : nullptr;
        check(agent && std::string(agent).find("BBL-Slicer") != std::string::npos, "catalog view carries the BBL-Slicer user agent");
        auto pump = [](long ms) { wxStopWatch clock; while (clock.Time()<ms) { wxYield(); wxMilliSleep(10); } };
        check(evaluates("(document.querySelector('button').click(),'yes')"), "DOM-only click delivered");
        pump(900); // wait past even the delayed synthetic callback before arming a real click
        check(handoffs == 0, "DOM-only click does not authorize a download");
        check(evaluates("document.elementFromPoint(130,110)?.closest('button')?'yes':'no'"), "button hit target is visible");
        if (mode == "webkit")
            check(evaluates("(window.sendModel=s=>window.webkit?.messageHandlers?.wx?.postMessage(s),'yes')"), "use WebKit page spelling");
        const auto pt = view->ClientToScreen(wxPoint(130,110));
        // A synchronous wxExecute normally disables all windows, dropping the gesture.
        const auto click = wxString::Format("xdotool mousemove %d %d click 1", pt.x, pt.y);
        check(wxExecute(click, wxEXEC_SYNC | wxEXEC_NODISABLE)==0, "pointer click inside isolated Xvfb display");
        wxStopWatch arm;
        while (arm.Time() < 500 && !evaluates("window.trusted===1?'yes':'no'")) pump(10);
        if (mode == "frame")
            check(!permits("https://media.example.invalid/frame"), "unrelated frame stays blocked");
        wxStopWatch deadline;
        while (deadline.Time()<3500 && handoffs==0) pump(20);
        pump(150);
        check(evaluates("window.trusted===1?'yes':'no'"), "one trusted click reached the WebKit button");
        check(handoffs==1 && receivedView==native, "one native download request despite duplicate callback");
        check(receivedFile=="https://makerworld.bblmw.cn/fixture/two.3mf?plate=2%2B4&part=3", "selected profile and encoded query preserved");
        check(view->GetCurrentURL().Contains("/studio/webview?modelid=723"), "catalog view not navigated to file");
        frame->Destroy();
    }
    void run() {
        if (mode == "bridge" || mode == "frame" || mode == "webkit") { bridge(static_cast<WebKitWebView*>(view->GetNativeBackend())); return; }
        if (mode != "route") { storage(static_cast<WebKitWebView*>(view->GetNativeBackend())); return; }
        const wxString base = "https://makerworld.com.cn";
        const wxString cb = base + "/api/sign-in/ticket?ticket=fixture&to=%2Fzh";
        check(permits(base + "/zh"), "normal catalog navigation");
        check(!permits(cb), "unsolicited callback rejected");
        const wxString login = "https://bambulab.cn/zh/sign-in?to=https%3A%2F%2Fmakerworld.com.cn%2Fapi%2Fsign-in%2Fticket&ticket=fixture";
        check(permits(login), "account page can open");
        auto* native = static_cast<WebKitWebView*>(view->GetNativeBackend());
        check(loadOffline(native, "<html><body>Offline account confirmation</body></html>", login), "committed Bambu sign-in document");
        check(!permits("https://makerworld.com/api/sign-in/ticket?ticket=fixture"), "no cross-region return");
        check(!permits(base + ".invalid/api/sign-in/ticket?ticket=fixture"), "no lookalike return");
        check(!permits(base + "/api/sign-in/ticket?ticket="), "no empty grant");
        check(!permits(base + "/api/sign-in/ticket?ticket=fixture&to=https%3A%2F%2Fother.invalid%2F"), "reject off-site destination");
        check(!permits(base + "/api/sign-in/ticket?ticket=fixture&to=%2F%2Fother.invalid"), "reject protocol-relative destination");
        check(!permits(base + "/api/sign-in/ticket?ticket=a&ticket=b"), "reject ambiguous callback");
        check(permits(cb), "manual Bambu return allowed after automatic phase ended");
        check(!permits(cb), "one return per account document");
        owner = false;
        check(!permits(base + "/zh"), "owner change closes access");
        frame->Destroy();
    }
public:
    bool OnInit() override {
        if (argc != 2 || !g_getenv("MAKER_FIXTURE_HOME") || g_strcmp0(g_get_home_dir(), g_getenv("MAKER_FIXTURE_HOME"))) return false;
        mode = wxString(argv[1]).ToStdString();
        root = g_get_home_dir();
        account = mode == "other" ? "offline-owner-B" : "offline-owner-A";
        frame = new wxFrame(nullptr, wxID_ANY, "Offline MakerPane", wxDefaultPosition, wxSize(1000, 700));
        const bool cn = mode != "region";
        if (mode == "logout") {
            check(Slic3r::GUI::Maker::forgetProfile(root, account, cn), "explicit logout retires the profile");
        }
        auto* pane = new MakerPane(frame, cn, [](std::string, bool){}, [this]{return owner;}, []{return std::string();}, root, account);
        for (auto* child : pane->GetChildren()) if (auto* v = dynamic_cast<wxWebView*>(child)) view = v;
        if (!view || !view->GetNativeBackend()) return false;
        frame->Show();
        CallAfter([this]{run();});
        return true;
    }
    int OnRun() override { wxApp::OnRun(); return failures ? 1 : 0; }
};
wxIMPLEMENT_APP(PaneTest);
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <wx/button.h>
#include <wx/webview.h>
#include <wx/stattext.h>
#include <wx/sizer.h>
#include <wx/uri.h>
#include <wx/filedlg.h>
#include <wx/msgdlg.h>
#include <functional>
#ifdef __linux__
#include <webkit2/webkit2.h>
#endif
#include "MakerDownload.hpp"
#include "MakerAction.hpp"
#include "MakerHandoff.hpp"
#include "MakerProfile.hpp"
#include "slic3r/GUI/Widgets/WebView.hpp"
#include <wx/panel.h>
#include <wx/timer.h>
#include <wx/weakref.h>
#include <wx/utils.h>
#include <utility>

namespace Slic3r::GUI {
// A separate browser, deliberately without the local homepage script bridge.
class MakerPane final : public wxPanel {
    wxWebView* view = nullptr;
    wxButton *models, *lab;
    wxStaticText* status;
    wxString base;
    const bool china;
    std::function<bool()> ownerCurrent;
    std::function<std::string()> issueTicket;
    bool closed = false;
    bool ready = false, startedLogin = false, authorizing = false, manualLogin = false;
    wxTimer loginDeadline{this};
    static bool ticketPage(const wxString& url) { return wxURI(url).GetPath() == "/api/sign-in/ticket"; }
    // The plug-in request and the website's interactive return are separate,
    // single-use transitions. Remember the committed document, not a pending URL:
    // WebKit may already report the destination during NAVIGATING.
    bool automaticReturn = false, webReturn = false;
    bool loginDocument(const wxString& url) const {
        if (!allowed(url)) return false;
        const wxURI uri(url);
        const wxString host = china ? "bambulab.cn" : "bambulab.com";
        if (uri.GetServer().Lower() != host && uri.GetServer().Lower() != "account." + host) return false;
        auto path = uri.GetPath();
        if (path.EndsWith("/")) path.RemoveLast();
        if (!path.EndsWith("/sign-in")) return false;
        bool found = false;
        for (const auto& param : wxSplit(uri.GetQuery(), '&', '\0')) {
            if (wxURI::Unescape(param.BeforeFirst('=')) != "to") continue;
            if (found) return false;
            const auto dest = wxURI::Unescape(param.AfterFirst('='));
            const auto endpoint = base + "/api/sign-in/ticket";
            if (dest != endpoint && !dest.StartsWith(endpoint + "?")) return false;
            found = true;
        }
        return found;
    }
    bool validReturn(const wxString& url) const {
        if (!url.StartsWith(base + "/api/sign-in/ticket?") || url.length() > 32768) return false;
        const wxURI uri(url);
        bool hasGrant = false, hasTarget = false;
        for (const auto& param : wxSplit(uri.GetQuery(), '&', '\0')) {
            const auto key = wxURI::Unescape(param.BeforeFirst('='));
            if (key == "ticket") {
                if (hasGrant || param.AfterFirst('=').empty()) return false;
                hasGrant = true;
            } else if (key == "to") {
                if (hasTarget) return false;
                hasTarget = true;
                auto dest = wxURI::Unescape(param.AfterFirst('='));
                if (dest.StartsWith(base + "/")) dest = dest.Mid(base.size());
                if (!dest.StartsWith("/") || dest.StartsWith("//") || dest.Contains("\\") ||
                    dest.Contains("\r") || dest.Contains("\n") || dest.Contains("\t")) return false;
            }
        }
        return hasGrant;
    }
    void fallback() {
        loginDeadline.Stop();
        automaticReturn = webReturn = authorizing = false;
        manualLogin = true;
        if (!current()) return;
        report("自动登录未完成，可点网页登录");
        view->LoadURL(landing());
    }
    void authorize() {
        if (!current() || !ready || !authorizing) return;
        // Keep the one-use grant local. The selected printer does not determine the identity.
        std::string target;
        try { target = Maker::sign_in(china, inLab, issueTicket()); }
        catch (...) { fallback(); return; }
        if (!current() || !authorizing) return;
        if (target.empty()) { fallback(); return; }
        automaticReturn = true;
        loginDeadline.StartOnce(20000);
        view->LoadURL(wxString::FromUTF8(target));
    }
    bool current() const { return !closed && !IsBeingDeleted() && ownerCurrent && ownerCurrent(); }
    void report(const char* text) {
        const auto message = wxString::FromUTF8(text);
        status->SetLabel(message);
        status->SetToolTip(message);
        Layout();
    }
    bool inLab = false;
    wxString landing() const { return base + (inLab ? "/zh/makerlab" : "/zh/studio/webview"); }
    static bool allowed(const wxString& url) {
        const wxURI uri(url);
        const auto host = uri.GetServer().Lower();
        return !uri.HasUserInfo() && uri.GetScheme().Lower() == "https" && (uri.GetPort().empty() || uri.GetPort()=="443") &&
            (host=="makerworld.com.cn" || host=="makerworld.com" || host=="account.bambulab.com" || host=="account.bambulab.cn" || host=="bambulab.cn" || host=="bambulab.com");
    }
    void mark(bool isLab) {
        inLab = isLab;
        models->SetForegroundColour(isLab ? wxColour("#abb7bd") : wxColour("#38cfb7"));
        lab->SetForegroundColour(!isLab ? wxColour("#abb7bd") : wxColour("#38cfb7"));
        models->Refresh(); lab->Refresh();
    }
    enum class Source { Picker, WebDownload, SelectedProfile };
    std::function<void(std::string, bool)> openProject;
    bool favorites = false, pendingAccount = false;
    void account(bool collections) {
        if (!ready || !current()) return;
        if (authorizing) { report("正在使用拓竹云登录，请稍候"); return; }
        favorites = collections; pendingAccount = true;
        status->SetLabel(wxString::FromUTF8("正在打开官网…"));
        view->LoadURL(base + "/zh");
    }
    void accountReady() {
        status->SetLabel(wxString::FromUTF8(favorites ? "登录后从头像进入收藏夹" : "请在官网确认账号"));
        wxString script = wxString::FromUTF8(R"MW((function(want){
          let tries=0;
          const timer=setInterval(()=>{
            if (++tries>24 || location.pathname!='/zh') {clearInterval(timer);return;}
            const visible=e=>e.getBoundingClientRect().width>0;
            const login=[...document.querySelectorAll('button')].find(e=>visible(e)&&/^(登录|Log In|Sign In)$/i.test(e.innerText.trim()));
            if(login){ clearInterval(timer);login.click();return; }
            if(!want)return;
            const link=[...document.links].find(a=>a.origin===location.origin && /^\/zh\/@[^/]+\/collections\/?$/.test(a.pathname) && /^(我的收藏|收藏夹|My Collections|Collections)$/i.test(a.innerText.trim()) && a.closest('header,nav,[role=menu]'));
            if(link){clearInterval(timer);location.assign(link.href);}
          },350);
        })(FLAG))MW");
        script.Replace("FLAG",favorites ? "true" : "false");
        view->RunScriptAsync(script);
    }
    void importFile(const wxString& file, Source source) {
        if (!current()) return;
        if (!file.Lower().EndsWith(".3mf") || !maker_file_ok(file.utf8_str().data())) {
            status->SetLabel(wxString::FromUTF8("不是完整的 3MF 文件")); return;
        }
#ifdef __linux__
        transferStage(source == Source::SelectedProfile ? "verified-profile" : "verified-file");
#endif
        auto deliver = openProject;
        wxWeakRef<MakerPane> keep(this);
        if (source == Source::WebDownload && wxMessageBox(wxString::FromUTF8("下载已完成，是否在 Orca 中打开此 3MF？\n")+file,
                    "MakerWorld",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,this)!=wxYES) return;
        if (keep && keep->current()) deliver(file.ToStdString(wxConvUTF8), source == Source::SelectedProfile);
    }
#ifdef __linux__
    WebKitWebContext* context = nullptr;
    WebKitDownload* active = nullptr;
    wxString target;
    bool failed = false;
    static constexpr const char* scriptWorld = "Orca.MakerWorld.Download";
    WebKitUserContentManager* content = nullptr;
    Maker::Request request;
    bool installing = false, fromProfile = false;
    // Opt-in, fixed categories only: no URLs, payloads, model names or account data.
    static void transferStage(const char* code) {
        if (g_strcmp0(g_getenv("ORCA_MAKER_DIAGNOSTICS"), "1") == 0)
            g_printerr("maker-transfer:%s\n", code);
    }
    const char* callbackError = nullptr;
    static void onModel(WebKitUserContentManager* sender, WebKitJavascriptResult* result, gpointer data) {
        auto* p = static_cast<MakerPane*>(data);
        if (sender != p->content || !p->current() || !p->IsShownOnScreen()) return;
        const auto url = p->view->GetCurrentURL().ToStdString(wxConvUTF8);
        if (!Maker::catalog(p->base.ToStdString(),url)) return;
        auto* js = webkit_javascript_result_get_js_value(result);
        if (!js || !jsc_value_is_string(js)) return;
        auto* bytes = jsc_value_to_string_as_bytes(js);
        if (!bytes) return;
        gsize n = 0;
        auto* chars = static_cast<const char*>(g_bytes_get_data(bytes,&n));
        std::string msg = chars && n <= 16389 ? std::string(chars,n) : std::string();
        g_bytes_unref(bytes);
        const auto now = g_get_monotonic_time() / 1000;
        if (p->active) { p->report("正在下载，请稍候"); return; }
        if (msg == "begin") {
            if (p->request.begin(url,now)) {
                p->callbackError = nullptr;
                transferStage("begin");
                p->report("正在请求所选打印配置…");
            }
        } else if (msg.rfind("stage:", 0) == 0) {
            for (const auto* code : {"wx", "webkit", "open", "accepted", "untrusted", "invalid", "login", "other"})
                if (msg.substr(6) == code) transferStage(code);
            if (msg == "stage:login") p->callbackError = "请先点网页登录，完成后重试";
            if (msg == "stage:invalid") p->callbackError = "模型下载链接格式无效，请重新选择配置";
            if (msg == "stage:untrusted") p->callbackError = "不支持此下载来源，请用网页版下载";
            if (p->callbackError) p->report(p->callbackError);
        } else if (msg == "timeout") {
            transferStage("timeout");
            p->request.reset(); p->report(p->callbackError ? p->callbackError : "网页未返回下载链接，尚未开始下载");
        } else if (msg.rfind("file:",0)==0 && p->request.take(url,now)) {
            transferStage("file");
            const auto file = msg.substr(5);
            if (!Maker::download_url(file)) { p->report("下载地址不受支持，请使用网页版"); return; }
            p->report("正在连接下载服务…");
            auto* native = static_cast<WebKitWebView*>(p->view->GetNativeBackend());
            p->installing = true;
            auto* download = webkit_web_view_download_uri(native,file.c_str());
            p->installing = false;
            if (!download) { p->report("无法开始下载，请重试"); return; }
            // The context may emit download-started either before or after the call returns.
            if (!p->active) p->watch(download,true);
            g_object_unref(download);
        }
    }
    bool installRelay(WebKitWebView* native) {
        auto* manager = webkit_web_view_get_user_content_manager(native);
        g_signal_connect(manager,"script-message-received::orcaMaker",G_CALLBACK(onModel),this);
        if (!webkit_user_content_manager_register_script_message_handler_in_world(manager,"orcaMaker",scriptWorld)) {
            g_signal_handlers_disconnect_by_data(manager,this); return false;
        }
        content = static_cast<WebKitUserContentManager*>(g_object_ref(manager));
        const gchar* domains[] = {"https://makerworld.com.cn/*", "https://makerworld.com/*", nullptr};
        auto* relay = webkit_user_script_new_for_world(maker_relay,WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
            WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,scriptWorld,domains,nullptr);
        webkit_user_content_manager_add_script(content,relay);
        webkit_user_script_unref(relay);
        return true;
    }
    void watch(WebKitDownload* d, bool profile) {
        transferStage(profile ? "profile" : "ordinary");
        active = static_cast<WebKitDownload*>(g_object_ref(d));
        request.reset(); fromProfile=profile; failed=false; target.clear();
        g_signal_connect(d,"decide-destination",G_CALLBACK(destination),this);
        g_signal_connect(d,"failed",G_CALLBACK(onFailure),this);
        g_signal_connect(d,"finished",G_CALLBACK(finished),this);
        g_signal_connect(d,"received-data",G_CALLBACK(progress),this);
    }
    static void started(WebKitWebContext*, WebKitDownload* d, gpointer data) {
        auto* p=static_cast<MakerPane*>(data);
        if (p->active==d || webkit_download_get_web_view(d)!=p->view->GetNativeBackend()) return;
        if (p->active || !p->current() || !p->view->GetCurrentURL().StartsWith(p->base+"/")) {
            webkit_download_cancel(d); return;
        }
        p->watch(d,p->installing);
    }
    static gboolean destination(WebKitDownload* d,const gchar* name,gpointer data) {
        auto* p=static_cast<MakerPane*>(data);
        if (p->active != d || !p->current()) { webkit_download_cancel(d); return TRUE; }
        transferStage("destination");
        auto* response = webkit_download_get_response(d);
        if (response) {
            const auto code = webkit_uri_response_get_status_code(response);
            const auto* finalUri = webkit_uri_response_get_uri(response);
            if (code < 200 || code >= 300 || webkit_uri_response_get_content_length(response) > 512ULL*1024*1024 ||
                (p->fromProfile && (!finalUri || !Maker::download_url(finalUri)))) {
                webkit_download_cancel(d); return TRUE;
            }
        }
        wxString file=wxString::FromUTF8(name?name:"");
        // Signed endpoints may omit Content-Disposition or give a UUID. Never use an arbitrary suffix.
        if (p->fromProfile && (!file.Lower().EndsWith(".3mf") || file.utf8_str().length()>180))
            file = "MakerWorld.3mf";
        if (!file.Lower().EndsWith(".3mf") || file.Contains("/") || file.Contains("\\") || file.StartsWith(".")) {
            webkit_download_cancel(d); return TRUE;
        }
        const char* downloads=g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
        wxString folder=wxString::FromUTF8(downloads?downloads:g_get_home_dir())+"/MakerWorld";
        if (g_mkdir_with_parents(folder.utf8_str(),0700)!=0) {webkit_download_cancel(d);return TRUE;}
        gchar* uuid=g_uuid_string_random();
        p->target=folder+"/"+wxString::FromUTF8(uuid).Left(8)+"-"+file;
        g_free(uuid);
        gchar* uri=g_filename_to_uri(p->target.utf8_str(),nullptr,nullptr);
        if (!uri) {webkit_download_cancel(d);return TRUE;}
        webkit_download_set_allow_overwrite(d,FALSE);
        webkit_download_set_destination(d,uri); g_free(uri);
        p->status->SetLabel(wxString::FromUTF8("正在下载 3MF…"));return TRUE;
    }
    static void progress(WebKitDownload* d,guint64,gpointer) {
        if (webkit_download_get_received_data_length(d)>512ULL*1024*1024) webkit_download_cancel(d);
    }
    static void onFailure(WebKitDownload*,GError*,gpointer data) {static_cast<MakerPane*>(data)->failed=true;}
    static void finished(WebKitDownload* d,gpointer data) {
        auto* p=static_cast<MakerPane*>(data);
        if (d != p->active) return;
        g_signal_handlers_disconnect_by_data(d,p);
        transferStage(p->failed ? "failed" : "finished");
        p->active=nullptr;
        g_object_unref(d);
        if (!p->current()) return;
        if(p->failed || p->target.empty()) {p->status->SetLabel(wxString::FromUTF8("下载未完成或不是 3MF"));return;}
        p->status->SetLabel(wxString::FromUTF8("已下载至 MakerWorld 文件夹"));
        // Snapshot the completed transfer: a later download may reuse the pane before CallAfter runs.
        const auto source = p->fromProfile ? Source::SelectedProfile : Source::WebDownload;
        p->CallAfter([p, file = p->target, source] {
            if (p->IsShownOnScreen() && p->current()) p->importFile(file, source);
        });
    }
#endif
public:
    bool accountCurrent() const { return current(); }
    ~MakerPane() override {
        closed = true;
        loginDeadline.Stop();
#ifdef __linux__
        if(context) {g_signal_handlers_disconnect_by_data(context,this);g_object_unref(context);}
        if (content) {
            g_signal_handlers_disconnect_by_data(content,this);
            webkit_user_content_manager_unregister_script_message_handler_in_world(content,"orcaMaker",scriptWorld);
            g_object_unref(content);
        }
        if (active) {
            g_signal_handlers_disconnect_by_data(active,this);
            webkit_download_cancel(active);
            g_object_unref(active);
        }
#endif
    }
    MakerPane(wxWindow* parent, bool cn, std::function<void(std::string, bool)> deliver,
              std::function<bool()> stillCurrent, std::function<std::string()> ticket,
              const std::string& dataDir, const std::string& accountId)
        : wxPanel(parent), base(wxString::FromUTF8(Maker::origin(cn))), china(cn),
          ownerCurrent(std::move(stillCurrent)), issueTicket(std::move(ticket)), openProject(std::move(deliver)) {
        SetBackgroundColour(wxColour("#23272b"));
        auto* root = new wxBoxSizer(wxVERTICAL);
        auto* bar = new wxBoxSizer(wxHORIZONTAL);
        auto button = [&](const wxString& text, auto fn) {
            auto* b = new wxButton(this,wxID_ANY,text,wxDefaultPosition,wxDefaultSize,wxBU_EXACTFIT|wxBORDER_NONE);
            b->SetBackgroundColour(wxColour("#23272b")); b->SetForegroundColour(wxColour("#d6dcdf"));
            b->Bind(wxEVT_BUTTON,[fn](wxCommandEvent&){fn();});
            bar->Add(b,0,wxALIGN_CENTER_VERTICAL|wxALL,FromDIP(5)); return b;
        };
        models=button(wxString::FromUTF8("在线模型"),[this]{open(false);});
        button(wxString::FromUTF8("我的收藏"),[this]{account(true);});
        button(wxString::FromUTF8("网页登录"),[this]{account(false);});
        button(wxString::FromUTF8("导入 3MF"),[this]{
            wxString folder;
#ifdef __linux__
            if(auto* dir=g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD)) folder=wxString::FromUTF8(dir);
#endif
            wxFileDialog dlg(this,wxString::FromUTF8("打开已下载的 3MF"),folder,wxEmptyString,"3MF (*.3mf)|*.3mf;*.3MF",wxFD_OPEN|wxFD_FILE_MUST_EXIST);
            if(dlg.ShowModal()==wxID_OK) importFile(dlg.GetPath(), Source::Picker);
        });
        lab=button("MakerLab",[this]{open(true);});
        button(wxString::FromUTF8("返回"),[this]{if(ready && current() && !authorizing && view->CanGoBack()) view->GoBack();});
        button(wxString::FromUTF8("刷新"),[this]{if (!ready || !current() || authorizing) return;
            if (ticketPage(view->GetCurrentURL())) open(inLab); else view->Reload();});
        status=new wxStaticText(this,wxID_ANY,wxEmptyString,wxDefaultPosition,wxDefaultSize,wxST_ELLIPSIZE_END);
        status->SetForegroundColour(wxColour("#abb7bd"));bar->Add(status,1,wxALIGN_CENTER_VERTICAL|wxLEFT,FromDIP(8));
        button(wxString::FromUTF8("浏览器打开"),[this]{wxLaunchDefaultBrowser(landing());});
        root->Add(bar,0,wxEXPAND|wxALL,FromDIP(4));
        SetSizer(root);
        // Set the per-owner profile before creating the native view. Never use
        // a default/shared browser context for this panel.
        auto config = wxWebView::NewConfiguration();
#ifdef __linux__
        if (!current()) return;
        const auto profile = Maker::profilePath(dataDir, accountId, cn);
        if (profile.empty() || !config.EnablePersistentStorage(true)) {
            report("无法创建独立网页目录，请检查本地目录权限"); return;
        }
        config.SetDataPath(wxString::FromUTF8(profile));
#else
        (void)dataDir; (void)accountId;
        if (!config.EnablePersistentStorage(false)) { report("无法隔离网页账号，请使用浏览器"); return; }
#endif
        view=wxWebView::New(config);
        if (!view || !view->Create(this,wxID_ANY,"about:blank")) {report("网页组件不可用");return;}
        // The site enables its host bridge only for a BBL-Slicer/BBL-App User-Agent; without the tag
        // the page silently refuses to hand over the download URL and we wait until timeout.
        view->SetUserAgent(WebView::UserAgent());
        if (!view->AddUserScript(wxString::FromUTF8(maker_action))) { report("网页组件无法初始化"); return; }
        root->Add(view,1,wxEXPAND);
#ifdef __linux__
        auto* native = static_cast<WebKitWebView*>(view->GetNativeBackend());
        if (!native) { report("网页组件不可用"); return; }
        {
            auto* ctx = webkit_web_view_get_context(native);
            auto* store = webkit_web_context_get_website_data_manager(ctx);
            if (!store || ctx == webkit_web_context_get_default() || webkit_web_view_is_ephemeral(native) ||
                g_strcmp0(webkit_website_data_manager_get_base_data_directory(store), (profile + "/data").c_str()) != 0 ||
                g_strcmp0(webkit_website_data_manager_get_base_cache_directory(store), (profile + "/cache").c_str()) != 0) {
                report("无法隔离网页账号，请使用浏览器"); return;
            }
            // WebKit persists only cookies with a site-specified lifetime.
            webkit_cookie_manager_set_persistent_storage(webkit_web_context_get_cookie_manager(ctx),
                (profile + "/cookies.sqlite").c_str(), WEBKIT_COOKIE_PERSISTENT_STORAGE_SQLITE);
            if (!installRelay(native)) {report("无法初始化模型下载，请使用网页版"); return;}
            context=webkit_web_view_get_context(native);
            g_object_ref(context);
            g_signal_connect(context,"download-started",G_CALLBACK(started),this);
        }
#endif
        view->Bind(wxEVT_WEBVIEW_NAVIGATING,[this](wxWebViewEvent& e){
            if (!current()) { e.Veto(); return; }
            // GTK also sends NAVIGATING for subframes, even vetoed ones. Revoke
            // the gesture only when the main document actually changes.
            if (ticketPage(e.GetURL())) {
                if ((!automaticReturn && !webReturn) || !validReturn(e.GetURL())) {
                    e.Veto();
                    report("登录链接无效或已使用，请重新点网页登录");
                    return;
                }
                automaticReturn = webReturn = false;
                report("正在返回 MakerWorld…");
            }
            if (e.GetURL() != "about:blank" && !allowed(e.GetURL())) {
                e.Veto();
#ifdef __linux__
                const auto scheme = wxURI(e.GetURL()).GetScheme().Lower();
                transferStage(scheme == "bambustudioopen" ? "open-uri" : scheme == "bambustudio" ? "studio-uri" :
                              scheme == "blob" ? "blob" : scheme == "https" ? "outside-https" : "outside");
#endif
                if (e.GetNavigationAction() == wxWEBVIEW_NAV_ACTION_USER) report("请用浏览器打开");
            }
        });
        view->Bind(wxEVT_WEBVIEW_NEWWINDOW,[this](wxWebViewEvent& e){
#ifdef __linux__
            transferStage("new-window");
#endif
            e.Veto(); const auto url=e.GetURL(); if(allowed(url) && !ticketPage(url)) CallAfter([this,url]{if (current() && !authorizing) view->LoadURL(url);});
        });
        view->Bind(wxEVT_WEBVIEW_LOADED,[this](wxWebViewEvent& e){
            if(e.GetURL()==view->GetCurrentURL() && allowed(e.GetURL())) {
                if (!current()) return;
                const auto path = wxURI(e.GetURL()).GetPath();
                if (authorizing) {
                    if (ticketPage(e.GetURL())) { fallback(); return; }
                    loginDeadline.Stop();
                    authorizing=false;
                    automaticReturn = false;
                }
                // Clear a stale login prompt on return, without claiming authentication.
                if (!e.GetURL().StartsWith(base+"/") || path.Contains("/login") || path.Contains("/sign-in"))
                    manualLogin = true;
                else
                    manualLogin = false;
                mark(path.Contains("/makerlab"));
                report(manualLogin ? "请在官网完成登录或验证" : "");
                if(pendingAccount && e.GetURL().BeforeFirst('?').BeforeFirst('#')==base+"/zh") {
                    pendingAccount=false; accountReady();
                }
            }
        });
        view->Bind(wxEVT_WEBVIEW_ERROR,[this](wxWebViewEvent& e){
            if (!current() || e.GetURL()=="about:blank") return;
            if (authorizing && ticketPage(e.GetURL())) { fallback(); return; }
            report("加载失败，请刷新或用浏览器打开");
        });
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){ if (authorizing) fallback(); },loginDeadline.GetId());
        ready=true;
        view->Bind(wxEVT_WEBVIEW_TITLE_CHANGED,[](wxWebViewEvent&){});
        view->Bind(wxEVT_WEBVIEW_NAVIGATED,[this](wxWebViewEvent& e){
#ifdef __linux__
            request.reset();
#endif
            webReturn = current() && loginDocument(e.GetURL());
        });
        view->Bind(wxEVT_WEBVIEW_SCRIPT_MESSAGE_RECEIVED,[](wxWebViewEvent&){});
    }
    void open(bool isLab) {
        if (!ready || !current() || authorizing) return;
        pendingAccount=false; mark(isLab);
        if (!startedLogin) {
            startedLogin = authorizing = true;
            report("正在使用拓竹云登录…");
            CallAfter([this]{authorize();});
        } else {
            report("正在加载…"); view->LoadURL(landing());
        }
    }
    static MakerPane* find(wxWindow* parent) {
        for(auto* child : parent->GetChildren()) if(auto* pane=dynamic_cast<MakerPane*>(child); pane && !pane->closed && !pane->IsBeingDeleted()) return pane;
        return nullptr;
    }
    static void close(wxWindow* parent) {
        if(auto* p=find(parent)) {
            p->closed = true;
            p->Hide();
            if (parent->GetSizer()) parent->GetSizer()->Detach(p);
            p->Destroy();
        }
    }
};
}
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
// 闪铸工坊 / Voxelshare model library pane.
//
// Flash Studio 1.7.26 shows its 模型推荐 inside an embedded WebView2 pointed at
// https://desktop.voxelshare.com/zh/recommend. That page is a public Nuxt site
// backed by a plain REST API whose CORS policy reflects every origin, so instead
// of embedding the vendor website (which brings its own sidebar and its own
// session) this pane hosts a local page and talks to the API directly.
//
// Browsing, categories and 3MF downloads need no account. The signed CDN link
// in print_configs.tmfDownloadUrl is what the native shell fetches, and that is
// also what turns it into a project in the Prepare tab.
#include <wx/panel.h>
#include <wx/webview.h>
#include <wx/sizer.h>
#include <wx/uri.h>
#include <wx/utils.h>
#include <wx/filename.h>
#include <functional>
#include <string>
#ifdef __linux__
#include <webkit2/webkit2.h>
#endif

namespace Slic3r::GUI {

class FlashLibraryPane final : public wxPanel {
public:
    using OpenProject = std::function<void(const std::string& path)>;

private:
    wxWebView* view = nullptr;
    OpenProject openProject;
    std::function<bool()> ownerCurrent;
    bool closed = false;
    bool ready = false;
#ifdef __linux__
    WebKitUserContentManager* content = nullptr;
    WebKitWebContext* context = nullptr;
    WebKitDownload* active = nullptr;
    wxString target;
    bool failed = false;
    static constexpr const char* channel = "orcaFlashLib";

    // Only the vendor's signed CDN may feed a download. Everything else is a
    // link out of the model page and goes to the browser instead.
    static bool allowedHost(const wxString& url) {
        if (url.length() > 4096) return false;
        const wxURI uri(url);
        const auto host = uri.GetServer().Lower();
        if (uri.GetScheme().Lower() != "https" || uri.HasUserInfo()) return false;
        if (!uri.GetPort().empty() && uri.GetPort() != "443") return false;
        // The vendor moves assets between webimage/cdn subdomains, so match on the
        // domain rather than a fixed list of hosts.
        return host == "voxelshare.com" || host.EndsWith(".voxelshare.com") ||
               host == "ie-backend-1349496149.cos.na-siliconvalley.myqcloud.com";
    }
    // 3MF is the only thing the Prepare tab can open as a project; STL and GLB
    // are imported as meshes by the same loader.
    static wxString safeName(const wxString& name) {
        wxString file = name;
        file.Replace("/", "_"); file.Replace("\\", "_");
        const wxString lower = file.Lower();
        if (file.length() > 180 || file.StartsWith(".") ||
            (!lower.EndsWith(".3mf") && !lower.EndsWith(".stl") && !lower.EndsWith(".glb")))
            return "VoxelshareModel.3mf";
        return file;
    }
    bool current() const { return !closed && !IsBeingDeleted() && (!ownerCurrent || ownerCurrent()); }

    static void onScript(WebKitUserContentManager* sender, WebKitJavascriptResult* result, gpointer data) {
        auto* pane = static_cast<FlashLibraryPane*>(data);
        if (sender != pane->content || !pane->current()) return;
        auto* js = webkit_javascript_result_get_js_value(result);
        if (!js || !jsc_value_is_string(js)) return;
        auto* bytes = jsc_value_to_string_as_bytes(js);
        if (!bytes) return;
        gsize n = 0;
        auto* chars = static_cast<const char*>(g_bytes_get_data(bytes, &n));
        std::string msg = (chars && n > 0 && n <= 8192) ? std::string(chars, n) : std::string();
        g_bytes_unref(bytes);
        if (msg.empty() || pane->active) return;
        // {"a":"open","u":"https://…/xxx.3mf","n":"name.3mf"}
        if (msg.find("\"a\":\"open\"") == std::string::npos) return;
        const auto u = msg.find("\"u\":\"");
        if (u == std::string::npos) return;
        const auto uend = msg.find('"', u + 5);
        if (uend == std::string::npos) return;
        const auto url = wxString::FromUTF8(msg.substr(u + 5, uend - u - 5));
        if (!allowedHost(url)) { pane->toast("下载地址不受支持"); return; }
        wxString name = "VoxelshareModel.3mf";
        const auto f = msg.find("\"n\":\"");
        if (f != std::string::npos) {
            const auto fend = msg.find('"', f + 5);
            if (fend != std::string::npos) name = wxString::FromUTF8(msg.substr(f + 5, fend - f - 5));
        }
        pane->start(url, safeName(name));
    }
    static void started(WebKitWebContext*, WebKitDownload* d, gpointer data) {
        auto* pane = static_cast<FlashLibraryPane*>(data);
        if (pane->active == d || webkit_download_get_web_view(d) != pane->view->GetNativeBackend()) return;
        if (pane->active) { webkit_download_cancel(d); return; }
        pane->watch(d);
    }
    static gboolean destination(WebKitDownload* d, const gchar* name, gpointer data) {
        auto* pane = static_cast<FlashLibraryPane*>(data);
        if (pane->active != d || !pane->current()) { webkit_download_cancel(d); return TRUE; }
        auto* response = webkit_download_get_response(d);
        if (response) {
            const auto code = webkit_uri_response_get_status_code(response);
            const auto length = webkit_uri_response_get_content_length(response);
            if (code < 200 || code >= 300 || length > 512ULL * 1024 * 1024) {
                webkit_download_cancel(d);
                return TRUE;
            }
        }
        const char* downloads = g_get_user_special_dir(G_USER_DIRECTORY_DOWNLOAD);
        wxString folder = wxString::FromUTF8(downloads ? downloads : g_get_home_dir()) + "/FlashforgeWorkshop";
        if (g_mkdir_with_parents(folder.utf8_str(), 0700) != 0) { webkit_download_cancel(d); return TRUE; }
        const wxString file = safeName(wxString::FromUTF8(name ? name : ""));
        wxString candidate = folder + "/" + file;
        if (wxFileName::FileExists(candidate)) {
            gchar* uuid = g_uuid_string_random();
            candidate = folder + "/" + wxString::FromUTF8(uuid).Left(8) + "-" + file;
            g_free(uuid);
        }
        gchar* uri = g_filename_to_uri(candidate.utf8_str(), nullptr, nullptr);
        if (!uri) { webkit_download_cancel(d); return TRUE; }
        pane->target = candidate;
        webkit_download_set_allow_overwrite(d, FALSE);
        webkit_download_set_destination(d, uri);
        g_free(uri);
        pane->toast("正在下载模型…");
        return TRUE;
    }
    static void progress(WebKitDownload* d, guint64, gpointer) {
        if (webkit_download_get_received_data_length(d) > 512ULL * 1024 * 1024) webkit_download_cancel(d);
    }
    static void onFailure(WebKitDownload*, GError*, gpointer data) { static_cast<FlashLibraryPane*>(data)->failed = true; }
    static void finished(WebKitDownload* d, gpointer data) {
        auto* pane = static_cast<FlashLibraryPane*>(data);
        if (d != pane->active) return;
        g_signal_handlers_disconnect_by_data(d, pane);
        pane->active = nullptr;
        g_object_unref(d);
        if (!pane->current()) return;
        if (pane->failed || pane->target.empty() || !wxFileName::FileExists(pane->target)) {
            pane->toast("下载未完成，请重试", true);
            return;
        }
        const auto path = pane->target.ToStdString(wxConvUTF8);
        pane->toast("已下载，正在打开…");
        pane->CallAfter([pane, path] {
            if (pane->current() && pane->openProject) pane->openProject(path);
        });
    }
    void start(const wxString& url, const wxString& /*name*/) {
        auto* native = static_cast<WebKitWebView*>(view->GetNativeBackend());
        if (!native) { toast("网页组件不可用", true); return; }
        target.clear(); failed = false;
        auto* download = webkit_web_view_download_uri(native, url.utf8_str());
        if (!download) { toast("无法开始下载", true); return; }
        if (!active) watch(download);
        g_object_unref(download);
    }
    void watch(WebKitDownload* d) {
        active = static_cast<WebKitDownload*>(g_object_ref(d));
        failed = false; target.clear();
        g_signal_connect(d, "decide-destination", G_CALLBACK(destination), this);
        g_signal_connect(d, "failed", G_CALLBACK(onFailure), this);
        g_signal_connect(d, "finished", G_CALLBACK(finished), this);
        g_signal_connect(d, "received-data", G_CALLBACK(progress), this);
    }
    void toast(const char* text, bool error = false) {
        std::string out = "window.flashToast && window.flashToast(\"";
        for (const char* p = text; *p; ++p) {
            if (*p == '"' || *p == '\\') out += '\\';
            out += *p;
        }
        out += error ? "\",true)" : "\")";
        view->RunScript(wxString::FromUTF8(out));
    }
#endif

public:
    FlashLibraryPane(wxWindow* parent, OpenProject deliver, std::function<bool()> stillCurrent, const wxString& page)
        : wxPanel(parent), openProject(std::move(deliver)), ownerCurrent(std::move(stillCurrent)) {
        SetBackgroundColour(wxColour("#1b1b1d"));
        auto* root = new wxBoxSizer(wxVERTICAL);
        auto config = wxWebView::NewConfiguration();
        config.EnablePersistentStorage(false);
        view = wxWebView::New(config);
        if (!view || !view->Create(this, wxID_ANY, "about:blank")) { Destroy(); return; }
        root->Add(view, 1, wxEXPAND);
        SetSizer(root);
#ifdef __linux__
        auto* native = static_cast<WebKitWebView*>(view->GetNativeBackend());
        if (native) {
            content = static_cast<WebKitUserContentManager*>(g_object_ref(webkit_web_view_get_user_content_manager(native)));
            g_signal_connect(content, "script-message-received::orcaFlashLib", G_CALLBACK(onScript), this);
            if (!webkit_user_content_manager_register_script_message_handler(content, channel)) {
                g_signal_handlers_disconnect_by_data(content, this);
            }
            context = static_cast<WebKitWebContext*>(g_object_ref(webkit_web_view_get_context(native)));
            if (context) g_signal_connect(context, "download-started", G_CALLBACK(started), this);
        }
#endif
        view->Bind(wxEVT_WEBVIEW_NAVIGATING, [this, page](wxWebViewEvent& e) {
            if (!current()) { e.Veto(); return; }
            if (e.GetURL() != page && e.GetURL() != "about:blank") {
                e.Veto();
                wxLaunchDefaultBrowser(e.GetURL());
            }
        });
        view->Bind(wxEVT_WEBVIEW_NEWWINDOW, [](wxWebViewEvent& e) {
            e.Veto();
            wxLaunchDefaultBrowser(e.GetURL());
        });
        view->Bind(wxEVT_WEBVIEW_ERROR, [this](wxWebViewEvent& e) {
            if (!current() || e.GetURL() == "about:blank") return;
#ifdef __linux__
            toast("页面加载失败，请检查网络后重试", true);
#endif
        });
        ready = true;
        view->LoadURL(page);
    }
    ~FlashLibraryPane() override {
        closed = true;
#ifdef __linux__
        if (content) {
            g_signal_handlers_disconnect_by_data(content, this);
            webkit_user_content_manager_unregister_script_message_handler(content, channel);
            g_object_unref(content);
        }
        if (active) {
            g_signal_handlers_disconnect_by_data(active, this);
            webkit_download_cancel(active);
            g_object_unref(active);
        }
        if (context) {
            // Detach before the web view goes away: a later download anywhere in
            // the app would otherwise land in a dead pointer.
            g_signal_handlers_disconnect_by_data(context, this);
            g_object_unref(context);
        }
#endif
    }
    static FlashLibraryPane* find(wxWindow* parent) {
        for (auto* child : parent->GetChildren())
            if (auto* pane = dynamic_cast<FlashLibraryPane*>(child); pane && !pane->closed && !pane->IsBeingDeleted()) return pane;
        return nullptr;
    }
    static void close(wxWindow* parent) {
        if (auto* p = find(parent)) {
            p->closed = true;
            p->Hide();
            if (parent->GetSizer()) parent->GetSizer()->Detach(p);
            p->Destroy();
        }
    }
};

} // namespace Slic3r::GUI

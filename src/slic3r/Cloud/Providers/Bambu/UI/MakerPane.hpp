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

namespace Slic3r::GUI {
// A separate browser, deliberately without the local homepage script bridge.
class MakerPane final : public wxPanel {
    wxWebView* view = nullptr;
    wxButton *models, *lab;
    wxStaticText* status;
    wxString base;
    bool inLab = false;
    wxString landing() const { return base + (inLab ? "/zh/makerlab" : "/zh/studio/webview"); }
    static bool allowed(const wxString& url) {
        const wxURI uri(url);
        const auto host = uri.GetServer().Lower();
        return uri.GetScheme().Lower() == "https" && (uri.GetPort().empty() || uri.GetPort()=="443") &&
            (host=="makerworld.com.cn" || host=="makerworld.com" || host=="account.bambulab.com" || host=="account.bambulab.cn" || host=="bambulab.cn" || host=="bambulab.com");
    }
    void mark(bool isLab) {
        inLab = isLab;
        models->SetForegroundColour(isLab ? wxColour("#abb7bd") : wxColour("#38cfb7"));
        lab->SetForegroundColour(!isLab ? wxColour("#abb7bd") : wxColour("#38cfb7"));
        models->Refresh(); lab->Refresh();
    }
    std::function<void(std::string)> openProject;
    bool favorites = false, pendingAccount = false;
    void account(bool collections) {
        if (!view) return;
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
    void importFile(const wxString& file, bool confirm) {
        if (!file.Lower().EndsWith(".3mf") || !maker_file_ok(file.utf8_str().data())) {
            status->SetLabel(wxString::FromUTF8("不是完整的 3MF 文件")); return;
        }
        auto deliver = openProject;
        if (confirm && wxMessageBox(wxString::FromUTF8("下载已完成，是否在 Orca 中打开此 3MF？\n")+file,
                    "MakerWorld",wxYES_NO|wxNO_DEFAULT|wxICON_QUESTION,this)!=wxYES) return;
        deliver(file.ToStdString(wxConvUTF8));
    }
#ifdef __linux__
    WebKitWebContext* context = nullptr;
    WebKitDownload* active = nullptr;
    wxString target;
    bool failed = false;
    static void started(WebKitWebContext*,WebKitDownload* d,gpointer data) {
        auto* p=static_cast<MakerPane*>(data);
        if (webkit_download_get_web_view(d)!=p->view->GetNativeBackend()) return;
        if (p->active || !p->view->GetCurrentURL().StartsWith(p->base+"/")) {webkit_download_cancel(d);return;}
        p->active=d; p->failed=false; p->target.clear();
        g_signal_connect(d,"decide-destination",G_CALLBACK(destination),p);
        g_signal_connect(d,"failed",G_CALLBACK(onFailure),p);
        g_signal_connect(d,"finished",G_CALLBACK(finished),p);
        g_signal_connect(d,"received-data",G_CALLBACK(progress),p);
    }
    static gboolean destination(WebKitDownload* d,const gchar* name,gpointer data) {
        auto* p=static_cast<MakerPane*>(data);
        wxString file=wxString::FromUTF8(name?name:"");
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
        g_signal_handlers_disconnect_by_data(d,p);p->active=nullptr;
        if(p->failed || p->target.empty()) {p->status->SetLabel(wxString::FromUTF8("下载未完成或不是 3MF"));return;}
        p->status->SetLabel(wxString::FromUTF8("已下载至 MakerWorld 文件夹"));
        p->CallAfter([p,file=p->target]{if(p->IsShownOnScreen()) p->importFile(file,true);});
    }
#endif
public:
    ~MakerPane() override {
#ifdef __linux__
        if(context) {g_signal_handlers_disconnect_by_data(context,this);g_object_unref(context);}
        if(active) {g_signal_handlers_disconnect_by_data(active,this);webkit_download_cancel(active);}
#endif
    }
    MakerPane(wxWindow* parent, bool cn, std::function<void(std::string)> deliver) : wxPanel(parent), openProject(deliver), base(cn ? "https://makerworld.com.cn" : "https://makerworld.com") {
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
            if(dlg.ShowModal()==wxID_OK) importFile(dlg.GetPath(),false);
        });
        lab=button("MakerLab",[this]{open(true);});
        button(wxString::FromUTF8("返回"),[this]{if(view && view->CanGoBack()) view->GoBack();});
        button(wxString::FromUTF8("刷新"),[this]{if(view) view->Reload();});
        status=new wxStaticText(this,wxID_ANY,wxEmptyString,wxDefaultPosition,wxDefaultSize,wxST_ELLIPSIZE_END);
        status->SetForegroundColour(wxColour("#abb7bd"));bar->Add(status,1,wxALIGN_CENTER_VERTICAL|wxLEFT,FromDIP(8));
        button(wxString::FromUTF8("浏览器打开"),[this]{wxLaunchDefaultBrowser(landing());});
        root->Add(bar,0,wxEXPAND|wxALL,FromDIP(4));
        view=wxWebView::New(this,wxID_ANY,"about:blank");
        SetSizer(root);
        if(!view) {status->SetLabel(wxString::FromUTF8("网页组件不可用")); return;}
        root->Add(view,1,wxEXPAND);
#ifdef __linux__
        if(auto* native=static_cast<WebKitWebView*>(view->GetNativeBackend())) {
            context=webkit_web_view_get_context(native);
            g_object_ref(context);
            g_signal_connect(context,"download-started",G_CALLBACK(started),this);
        }
#endif
        view->Bind(wxEVT_WEBVIEW_NAVIGATING,[this](wxWebViewEvent& e){
            if(e.GetURL()!="about:blank" && !allowed(e.GetURL())) {e.Veto(); status->SetLabel(wxString::FromUTF8("请用浏览器打开"));}
        });
        view->Bind(wxEVT_WEBVIEW_NEWWINDOW,[this](wxWebViewEvent& e){
            e.Veto(); const auto url=e.GetURL(); if(allowed(url)) CallAfter([this,url]{view->LoadURL(url);});
        });
        view->Bind(wxEVT_WEBVIEW_LOADED,[this](wxWebViewEvent& e){
            if(e.GetURL()==view->GetCurrentURL() && allowed(e.GetURL())) {
                mark(wxURI(e.GetURL()).GetPath().Contains("/makerlab")); status->SetLabel(wxEmptyString);
                if(pendingAccount && e.GetURL().BeforeFirst('?').BeforeFirst('#')==base+"/zh") {
                    pendingAccount=false; accountReady();
                }
            }
        });
        view->Bind(wxEVT_WEBVIEW_ERROR,[this](wxWebViewEvent&){status->SetLabel(wxString::FromUTF8("加载失败，请刷新或用浏览器打开"));});
        view->Bind(wxEVT_WEBVIEW_TITLE_CHANGED,[](wxWebViewEvent&){});
        view->Bind(wxEVT_WEBVIEW_NAVIGATED,[](wxWebViewEvent&){});
        view->Bind(wxEVT_WEBVIEW_SCRIPT_MESSAGE_RECEIVED,[](wxWebViewEvent&){});
    }
    void open(bool isLab) {
        pendingAccount=false; mark(isLab);
        if(view) {status->SetLabel(wxString::FromUTF8("正在加载…"));view->LoadURL(landing());}
    }
    static MakerPane* find(wxWindow* parent) {
        for(auto* child : parent->GetChildren()) if(auto* pane=dynamic_cast<MakerPane*>(child)) return pane;
        return nullptr;
    }
    static void close(wxWindow* parent) {
        if(auto* p=find(parent)) { p->Hide(); if(parent->GetSizer()) p->Destroy(); }
    }
};
}
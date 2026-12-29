// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <wx/button.h>
#include <wx/webview.h>
#include <wx/stattext.h>
#include <wx/sizer.h>
#include <wx/uri.h>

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
            (host=="makerworld.com.cn" || host=="makerworld.com" || host=="account.bambulab.com" || host=="account.bambulab.cn");
    }
    void mark(bool isLab) {
        inLab = isLab;
        models->SetForegroundColour(isLab ? wxColour("#abb7bd") : wxColour("#38cfb7"));
        lab->SetForegroundColour(!isLab ? wxColour("#abb7bd") : wxColour("#38cfb7"));
        models->Refresh(); lab->Refresh();
    }
public:
    MakerPane(wxWindow* parent, bool cn) : wxPanel(parent), base(cn ? "https://makerworld.com.cn" : "https://makerworld.com") {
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
        view->Bind(wxEVT_WEBVIEW_NAVIGATING,[this](wxWebViewEvent& e){
            if(e.GetURL()!="about:blank" && !allowed(e.GetURL())) {e.Veto(); status->SetLabel(wxString::FromUTF8("请用浏览器打开"));}
        });
        view->Bind(wxEVT_WEBVIEW_NEWWINDOW,[this](wxWebViewEvent& e){
            e.Veto(); const auto url=e.GetURL(); if(allowed(url)) CallAfter([this,url]{view->LoadURL(url);});
        });
        view->Bind(wxEVT_WEBVIEW_LOADED,[this](wxWebViewEvent& e){
            if(e.GetURL()==view->GetCurrentURL() && allowed(e.GetURL())) {
                mark(wxURI(e.GetURL()).GetPath().Contains("/makerlab")); status->SetLabel(wxEmptyString);
            }
        });
        view->Bind(wxEVT_WEBVIEW_ERROR,[this](wxWebViewEvent&){status->SetLabel(wxString::FromUTF8("加载失败，请刷新或用浏览器打开"));});
        view->Bind(wxEVT_WEBVIEW_TITLE_CHANGED,[](wxWebViewEvent&){});
        view->Bind(wxEVT_WEBVIEW_NAVIGATED,[](wxWebViewEvent&){});
        view->Bind(wxEVT_WEBVIEW_SCRIPT_MESSAGE_RECEIVED,[](wxWebViewEvent&){});
    }
    void open(bool isLab) {
        mark(isLab);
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

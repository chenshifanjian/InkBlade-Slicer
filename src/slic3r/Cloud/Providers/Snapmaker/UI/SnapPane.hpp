// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <wx/panel.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/process.h>
#include <fstream>
#include <nlohmann/json.hpp>
#include <wx/sizer.h>
#include <wx/stattext.h>
#include <wx/stream.h>
#include <wx/timer.h>
#include <wx/webview.h>
#include <wx/app.h>
#include <functional>
#include "slic3r/GUI/GUI_App.hpp"
#include "slic3r/Utils/NetworkAgent.hpp"

// Local Gateway owns its account. Do not install Orca's script-message bridge here.
class SnapPane final : public wxPanel {
    wxTimer clock{this};
    wxProcess* child = nullptr;
    wxWebView* view = nullptr;
    wxStaticText* label;
    wxString config, script, origin, devices, account;
    std::string buffer;
    bool wantDevices = true;
    int ticks = 0;
    std::function<bool()> permitted;
    std::function<void()> denied;
    std::function<void(bool)> session_changed;
    void fail() {
        Stop();
        label->SetLabel(wxString::FromUTF8("快造云不可用，请关闭旧测试窗口、检查组件后重试。"));
        label->Show(); Layout();
    }
    void poll() {
        if (!permitted()) { Stop(); denied(); return; }
        if (view) {
            // Keep the sidebar account name/avatar in step with the vendor session
            // even while the dialog stays hidden; the gateway exposes the profile only
            // once login lands in the embedded web client.
            ++ticks;
            if (session_changed && ((IsShownOnScreen() ? ticks % 4 : ticks % 40) == 0)) session_changed(true);
            // After login lands in the embedded page, jump to the device/control page
            // automatically; the user should not have to reopen the cloud dialog.
            if (!wantDevices && ticks % 8 == 0) {
                unsigned code = 0; std::string body;
                auto* agent = Slic3r::GUI::wxGetApp().getAgent();
                if (agent && agent->get_user_print_info(&code, &body, "snapmaker") == 0 &&
                    body.find("dev_id") != std::string::npos) {
                    wantDevices = true;
                    view->LoadURL(devices);
                }
            }
            return;
        }
        if (!child || ++ticks > 900) { fail(); return; }
        while (child->IsInputAvailable() && buffer.size()<4200) {
            auto* in=child->GetInputStream();
            char bytes[512]; in->Read(bytes,sizeof bytes);
            if (!in->LastRead()) break;
            buffer.append(bytes,in->LastRead());
        }
        if (buffer.size()>=4200) { fail(); return; }
        auto split=buffer.find('\n');
        if (split==std::string::npos || buffer.find('\n',split+1)==std::string::npos) return;
        devices=wxString::FromUTF8(buffer.substr(0,split).c_str());
        account=wxString::FromUTF8(buffer.substr(split+1,buffer.size()-split-2).c_str());
        wxString rest;
        unsigned long port=0;
        if (!devices.StartsWith("http://127.0.0.1:",&rest) || !rest.Contains("/") ||
            !rest.BeforeFirst('/').IsNumber() || !rest.BeforeFirst('/').ToULong(&port) || port==0 || port>65535) { fail(); return; }
        origin=wxString::Format("http://127.0.0.1:%lu/",port);
        if (!devices.StartsWith(origin) || !account.StartsWith(origin)) { fail(); return; }
        view=wxWebView::New(this,wxID_ANY,"about:blank");
        if (!view) { fail(); return; }
        view->Bind(wxEVT_WEBVIEW_NAVIGATING,[this](wxWebViewEvent& e){
            if (e.GetURL()!="about:blank" && !e.GetURL().StartsWith(origin)) e.Veto();
        });
        view->Bind(wxEVT_WEBVIEW_NEWWINDOW,[](wxWebViewEvent& e){e.Veto();});
        label->Hide(); GetSizer()->Add(view,1,wxEXPAND); Layout();
        clock.Start(500); if (session_changed) session_changed(true); view->LoadURL(wantDevices ? devices : account);
    }
public:
    SnapPane(wxWindow* parent,const wxString& path,const wxString& configPath,std::function<bool()> check,std::function<void()> close,std::function<void(bool)> session = {})
        :wxPanel(parent),config(configPath),script(path),permitted(check),denied(close),session_changed(std::move(session)) {
        SetSizer(new wxBoxSizer(wxVERTICAL));
        label=new wxStaticText(this,wxID_ANY,wxEmptyString);
        GetSizer()->Add(label,0,wxALL,16);
        Bind(wxEVT_TIMER,[this](wxTimerEvent&){poll();},clock.GetId());
        Bind(wxEVT_END_PROCESS,[this](wxProcessEvent& e){
            if(child && child->GetPid()==e.GetPid()){delete child;child=nullptr;fail();
                if(e.GetExitCode()==2) label->SetLabel(wxString::FromUTF8("请完成引导并在偏好设置中启用快造云。"));
                if(e.GetExitCode()==3) label->SetLabel(wxString::FromUTF8("快造云已在其他窗口运行。"));
            }
        });
    }
    void Open(bool device) {
        if (!permitted()) {Stop(); denied();return;}
        wantDevices=device;
        if (view) {view->LoadURL(device ? devices : account);return;}
        if (child) return;
        if (!wxFileExists(script)) {label->SetLabel(wxString::FromUTF8("快造云组件缺失，请重新安装多云版。"));return;}
        label->SetLabel(wxString::FromUTF8("正在连接快造云…")); label->Show(); Layout();
        const wchar_t* args[]={L"/usr/bin/python3",L"-IB",script.wc_str(),L"--embedded",config.wc_str(),nullptr};
        child=new wxProcess(this); child->Redirect();
        if(wxExecute(args,wxEXEC_ASYNC,child)<=0){delete child;child=nullptr;fail();return;}
        clock.Start(100);
    }
    // Sidebar sign-out: revoke the vendor session on the loopback gateway, then tear
    // the pane down (killing the gateway drops its in-memory login) and forget the state file.
    void Logout() {
        wxString base = origin;
        if (base.empty()) {
            const wxString path = wxFileName(config).GetPath() + wxFILE_SEP_PATH + "snapmaker_gateway.json";
            std::ifstream in(std::string(path.ToUTF8()));
            if (in) {
                nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
                if (!j.is_discarded() && j.is_object() && j.contains("base_url") && j["base_url"].is_string())
                    base = wxString::FromUTF8(j["base_url"].get<std::string>());
            }
        }
        while (base.EndsWith("/")) base.RemoveLast();
        // Only ever talk to the loopback gateway; the URL comes from a local state file.
        const wxString port = base.StartsWith("http://127.0.0.1:") ? base.Mid(17) : wxString();
        if (!port.empty() && port.IsNumber()) {
            wxExecute("curl -s --max-time 4 -X POST " + base + "/api/logout", wxEXEC_SYNC | wxEXEC_HIDE_CONSOLE);
        }
        Stop();
        wxRemoveFile(wxFileName(config).GetPath() + wxFILE_SEP_PATH + "snapmaker_gateway.json");
        if (session_changed) session_changed(false);
    }
    void Stop() {
        if (session_changed) session_changed(false);
        clock.Stop(); ticks=0; buffer.clear();
        if(view){GetSizer()->Detach(view);view->Hide();view->Destroy();view=nullptr;}
        if(child){
            // The embedded helper owns snapmaker.lock for its whole life. Detaching
            // without terminating it left the lock held and the next login failed
            // with "already running in another window". Tear down the gateway
            // child first, then the helper itself, before releasing our handle.
            const long pid = child->GetPid();
            if (pid > 0) {
                wxExecute(wxString::Format("pkill -TERM -P %ld", pid),
                          wxEXEC_SYNC | wxEXEC_HIDE_CONSOLE);
                wxKill(pid, wxSIGTERM, nullptr, wxKILL_NOCHILDREN);
                wxMilliSleep(200);
                wxKill(pid, wxSIGKILL, nullptr, wxKILL_NOCHILDREN);
            }
            child->CloseOutput();
            child->Detach();
            child=nullptr;
        }
    }
    ~SnapPane() override {Stop();}
};
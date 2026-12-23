// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <wx/panel.h>
#include <wx/control.h>
#include <wx/process.h>
#include <wx/button.h>
#include <wx/textctrl.h>
#include <wx/listbox.h>
#include <wx/stattext.h>
#include <wx/sizer.h>
#include <wx/timer.h>
#include <wx/stream.h>
#include <wx/msgdlg.h>
#include <wx/filefn.h>
#include <wx/filename.h>
#include <wx/dcbuffer.h>
#include <wx/graphics.h>
#include <wx/statbmp.h>
#include <wx/image.h>
#include <wx/utils.h>
#include <nlohmann/json.hpp>
#include <chrono>
#include <cstdio>
#include <functional>
#include <memory>

// ---- Small owner-drawn widgets so the vendor login pane matches the app theme ----
namespace flash_ui {

const wxColour kPaneBg(0x2b, 0x2d, 0x30);
const wxColour kCardBg(0x33, 0x36, 0x3b);
const wxColour kCardBorder(0x47, 0x4b, 0x52);
const wxColour kFieldBg(0x26, 0x28, 0x2c);
const wxColour kFieldBorder(0x47, 0x4b, 0x52);
const wxColour kAccent(0x3d, 0x8d, 0xff);
const wxColour kAccentHover(0x5a, 0xa0, 0xff);
const wxColour kAccentDown(0x2f, 0x7a, 0xe6);
const wxColour kText(0xf2, 0xf4, 0xf7);
const wxColour kMuted(0x9a, 0xa1, 0xac);
const wxColour kFaint(0x77, 0x7e, 0x89);
const wxColour kError(0xff, 0x8a, 0x8a);
const wxColour kSuccess(0x6f, 0xd0, 0x8c);

class RoundedPanel : public wxPanel
{
    wxColour bg_, border_;
    int radius_;

public:
    RoundedPanel(wxWindow* parent, const wxColour& bg, const wxColour& border = wxNullColour, int radius = 12)
        : wxPanel(parent, wxID_ANY), bg_(bg), border_(border), radius_(radius)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetBackgroundColour(bg_);
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
            wxAutoBufferedPaintDC dc(this);
            const wxColour outer = GetParent() ? GetParent()->GetBackgroundColour() : kPaneBg;
            dc.SetBackground(wxBrush(outer));
            dc.Clear();
            std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
            if (!gc)
                return;
            gc->SetBrush(wxBrush(bg_));
            if (border_.IsOk())
                gc->SetPen(wxPen(border_, 1));
            else
                gc->SetPen(*wxTRANSPARENT_PEN);
            const double w = GetSize().x, h = GetSize().y;
            gc->DrawRoundedRectangle(0.5, 0.5, w - 1.0, h - 1.0, radius_);
        });
    }
};

class RoundedButton : public wxControl
{
public:
    enum Kind { Primary, Secondary, Danger };

private:
    wxString label_;
    Kind kind_;
    int radius_;
    bool hover_ = false, down_ = false;

    wxColour fill() const
    {
        if (!IsEnabled())
            return wxColour(0x39, 0x40, 0x4b);
        if (kind_ == Primary)
            return down_ ? kAccentDown : (hover_ ? kAccentHover : kAccent);
        if (kind_ == Danger)
            return down_ ? wxColour(0x4a, 0x2c, 0x30) : (hover_ ? wxColour(0x44, 0x30, 0x34) : wxColour(0x36, 0x39, 0x3f));
        return down_ ? wxColour(0x3f, 0x44, 0x4c) : (hover_ ? wxColour(0x46, 0x4b, 0x54) : wxColour(0x3a, 0x3e, 0x45));
    }
    wxColour edge() const
    {
        if (!IsEnabled())
            return wxColour(0x45, 0x4a, 0x52);
        if (kind_ == Primary)
            return wxColour(0, 0, 0, 0);
        if (kind_ == Danger)
            return wxColour(0x6b, 0x45, 0x4a);
        return wxColour(0x4e, 0x54, 0x5d);
    }
    wxColour ink() const
    {
        if (!IsEnabled())
            return wxColour(0x7d, 0x86, 0x92);
        if (kind_ == Primary)
            return *wxWHITE;
        if (kind_ == Danger)
            return kError;
        return wxColour(0xe5, 0xe9, 0xf0);
    }

public:
    RoundedButton(wxWindow* parent, const wxString& label, Kind kind = Primary, int radius = 10)
        : wxControl(parent, wxID_ANY, wxDefaultPosition, wxDefaultSize, wxBORDER_NONE), label_(label), kind_(kind), radius_(radius)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetCursor(wxCursor(wxCURSOR_HAND));
        SetFont(parent->GetFont().Bold());
        SetMinSize(FromDIP(wxSize(-1, 46)));
        Bind(wxEVT_PAINT, &RoundedButton::OnPaint, this);
        Bind(wxEVT_ENTER_WINDOW, [this](wxMouseEvent&) { hover_ = true; Refresh(); });
        Bind(wxEVT_LEAVE_WINDOW, [this](wxMouseEvent&) { hover_ = false; down_ = false; Refresh(); });
        Bind(wxEVT_LEFT_DOWN, [this](wxMouseEvent&) {
            if (!IsEnabled())
                return;
            down_ = true;
            Refresh();
            if (!HasCapture())
                CaptureMouse();
        });
        Bind(wxEVT_LEFT_UP, [this](wxMouseEvent& e) {
            if (HasCapture())
                ReleaseMouse();
            const bool fire = down_ && IsEnabled() && GetClientRect().Contains(e.GetPosition());
            down_ = false;
            Refresh();
            if (fire) {
                wxCommandEvent ev(wxEVT_BUTTON, GetId());
                ev.SetEventObject(this);
                ProcessWindowEvent(ev);
            }
        });
    }
    void SetLabel(const wxString& s) override
    {
        label_ = s;
        Refresh();
    }
    wxString GetLabel() const override { return label_; }
    bool Enable(bool enable = true) override
    {
        const bool r = wxControl::Enable(enable);
        Refresh();
        return r;
    }

private:
    void OnPaint(wxPaintEvent&)
    {
        wxAutoBufferedPaintDC dc(this);
        const wxColour outer = GetParent() ? GetParent()->GetBackgroundColour() : kPaneBg;
        dc.SetBackground(wxBrush(outer));
        dc.Clear();
        std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
        if (!gc)
            return;
        const double w = GetSize().x, h = GetSize().y;
        gc->SetBrush(wxBrush(fill()));
        const wxColour ec = edge();
        if (ec.Alpha() == 0)
            gc->SetPen(*wxTRANSPARENT_PEN);
        else
            gc->SetPen(wxPen(ec, 1));
        gc->DrawRoundedRectangle(0.5, 0.5, w - 1.0, h - 1.0, radius_);
        gc->SetFont(GetFont(), ink());
        double tw = 0, th = 0;
        gc->GetTextExtent(label_, &tw, &th);
        gc->DrawText(label_, (w - tw) / 2.0, (h - th) / 2.0);
    }
};

class RoundedField : public wxPanel
{
    wxTextCtrl* edit_;
    int radius_;
    bool focused_ = false;

public:
    RoundedField(wxWindow* parent, long style = 0, int radius = 10)
        : wxPanel(parent, wxID_ANY), radius_(radius)
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetBackgroundColour(kCardBg);
        SetMinSize(FromDIP(wxSize(-1, 46)));
        auto* s = new wxBoxSizer(wxHORIZONTAL);
        edit_ = new wxTextCtrl(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, style | wxBORDER_NONE);
        edit_->SetBackgroundColour(kFieldBg);
        edit_->SetForegroundColour(kText);
        edit_->SetFont(parent->GetFont());
        s->Add(edit_, 1, wxEXPAND | wxLEFT | wxRIGHT | wxALIGN_CENTER_VERTICAL, FromDIP(14));
        SetSizer(s);
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
            wxAutoBufferedPaintDC dc(this);
            const wxColour outer = GetParent() ? GetParent()->GetBackgroundColour() : kCardBg;
            dc.SetBackground(wxBrush(outer));
            dc.Clear();
            std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
            if (!gc)
                return;
            gc->SetBrush(wxBrush(kFieldBg));
            gc->SetPen(wxPen(focused_ ? kAccent : kFieldBorder, focused_ ? 2 : 1));
            const double w = GetSize().x, h = GetSize().y;
            gc->DrawRoundedRectangle(1.0, 1.0, w - 2.0, h - 2.0, radius_);
        });
        edit_->Bind(wxEVT_SET_FOCUS, [this](wxFocusEvent& e) {
            focused_ = true;
            Refresh();
            e.Skip();
        });
        edit_->Bind(wxEVT_KILL_FOCUS, [this](wxFocusEvent& e) {
            focused_ = false;
            Refresh();
            e.Skip();
        });
    }
    wxTextCtrl* Input() const { return edit_; }
    wxString Value() const { return edit_->GetValue(); }
    bool Empty() const { return edit_->IsEmpty(); }
    void ClearText() { edit_->Clear(); }
    void FocusEdit() { edit_->SetFocus(); }
    void Hint(const wxString& hint) { edit_->SetHint(hint); }
    void Limit(long n) { edit_->SetMaxLength(n); }
    void Name(const wxString& n) { edit_->SetName(n); }
    void Enter(std::function<void()> cb) { edit_->Bind(wxEVT_TEXT_ENTER, [cb](wxCommandEvent&) { cb(); }); }
};

class SegmentedTabs : public wxPanel
{
    wxString left_, right_;
    int active_ = 0;
    std::function<void(int)> changed_;

public:
    SegmentedTabs(wxWindow* parent, const wxString& left, const wxString& right, std::function<void(int)> changed)
        : wxPanel(parent, wxID_ANY), left_(left), right_(right), changed_(std::move(changed))
    {
        SetBackgroundStyle(wxBG_STYLE_PAINT);
        SetBackgroundColour(kCardBg);
        SetMinSize(FromDIP(wxSize(-1, 42)));
        SetCursor(wxCursor(wxCURSOR_HAND));
        Bind(wxEVT_PAINT, [this](wxPaintEvent&) {
            wxAutoBufferedPaintDC dc(this);
            const wxColour outer = GetParent() ? GetParent()->GetBackgroundColour() : kCardBg;
            dc.SetBackground(wxBrush(outer));
            dc.Clear();
            std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
            if (!gc)
                return;
            const double w = GetSize().x, h = GetSize().y;
            gc->SetBrush(wxBrush(wxColour(0x26, 0x28, 0x2c)));
            gc->SetPen(*wxTRANSPARENT_PEN);
            gc->DrawRoundedRectangle(0.5, 0.5, w - 1.0, h - 1.0, 11);
            const double half = (w - 8.0) / 2.0;
            const double x0 = 4.0 + (active_ ? half : 0.0);
            gc->SetBrush(wxBrush(wxColour(0x45, 0x4b, 0x55)));
            gc->DrawRoundedRectangle(x0, 4.0, half, h - 8.0, 8);
            wxFont f = GetFont();
            const wxString labels[2] = {left_, right_};
            for (int i = 0; i < 2; ++i) {
                gc->SetFont(i == active_ ? f.Bold() : f, i == active_ ? kText : kMuted);
                double tw = 0, th = 0;
                gc->GetTextExtent(labels[i], &tw, &th);
                gc->DrawText(labels[i], 4.0 + i * half + (half - tw) / 2.0, (h - th) / 2.0);
            }
        });
        Bind(wxEVT_LEFT_UP, [this](wxMouseEvent& e) {
            const int idx = e.GetX() > GetSize().x / 2 ? 1 : 0;
            SetActive(idx);
            if (changed_)
                changed_(idx);
        });
    }
    void SetActive(int idx)
    {
        if (idx == active_)
            return;
        active_ = idx;
        Refresh();
    }
};

inline std::string first_utf8_glyph(const std::string& s)
{
    if (s.empty())
        return {};
    const unsigned char c = static_cast<unsigned char>(s[0]);
    size_t n = (c < 0x80) ? 1 : ((c >> 5) == 0x6 ? 2 : ((c >> 4) == 0xe ? 3 : 4));
    if (n > s.size())
        n = s.size();
    return s.substr(0, n);
}

} // namespace flash_ui

// Only the native pane handles user credentials. The SDK worker receives them over stdin.
class FlashPane final : public wxPanel
{
    wxTimer timer{this};
    wxProcess* worker{nullptr};
    wxString binary, library, settings, config;
    flash_ui::RoundedField *phone, *code, *password;
    flash_ui::RoundedButton *sms, *login, *refresh, *logout, *retry;
    flash_ui::SegmentedTabs* tabs;
    wxStaticText *status, *name_label, *avatar_letter;
    wxStaticBitmap* avatar_image{nullptr};
    wxString sms_label_last_;
    wxPanel *card, *session_card, *pw_panel, *sms_panel;
    wxListBox* devices;
    std::string buffer;
    std::string nick_, account_, avatar_, avatar_loaded_;
    bool ready = false, busy = false, authenticated = false;
    bool use_password = true;
    bool status_probe = false;
    bool show_devices = false;
    bool sms_waiting = true;
    std::chrono::steady_clock::time_point sms_next_{};
    std::function<bool()> permitted;
    std::function<void()> denied;
    std::function<void(bool)> auth_changed;
    std::function<void(const std::string&, const std::string&, const std::string&)> user_changed;

    wxFont font_delta(int delta, bool bold = false) const
    {
        wxFont f = GetFont();
        if (f.GetPointSize() > 0)
            f.SetPointSize(std::max(8, f.GetPointSize() + delta));
        if (bold)
            f.MakeBold();
        return f;
    }
    // kind: 0 neutral, 1 error, 2 success
    void say(const wxString& text, int kind = 0)
    {
        if (!status)
            return;
        status->SetForegroundColour(kind == 1 ? flash_ui::kError : (kind == 2 ? flash_ui::kSuccess : flash_ui::kMuted));
        status->SetLabel(text);
        status->Wrap(FromDIP(380));
        if (card)
            card->Layout();
        Layout();
    }
    void start_sms_cooldown()
    {
        sms_waiting = true;
        sms_next_ = std::chrono::steady_clock::now() + std::chrono::seconds(60);
        update_sms_button();
    }
    void update_sms_button()
    {
        if (!sms)
            return;
        int remain = 0;
        if (sms_waiting) {
            auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(sms_next_ - std::chrono::steady_clock::now()).count();
            remain = ms > 0 ? static_cast<int>((ms + 999) / 1000) : 0;
            if (remain <= 0)
                sms_waiting = false;
        }
        wxString text = sms_waiting ? wxString::Format(wxString::FromUTF8("%d 秒后重发"), remain)
                                    : wxString::FromUTF8("获取验证码");
        if (text != sms_label_last_) {
            sms_label_last_ = text;
            sms->SetLabel(text);
        }
        sms->Enable(ready && !busy && !authenticated && !sms_waiting);
    }
    void set_mode(bool password_mode)
    {
        use_password = password_mode;
        pw_panel->Show(use_password);
        sms_panel->Show(!use_password);
        if (status && !busy && !authenticated)
            say("");
        card->Layout();
        card->GetParent()->Layout();
        Layout();
    }
    void do_login()
    {
        if (use_password) {
            if (phone->Empty() || password->Empty()) {
                say(wxString::FromUTF8("请输入账号和密码"), 1);
                return;
            }
            send({{"action", "login_password"}, {"user", phone->Value().ToStdString()}, {"password", password->Value().ToStdString()}});
            password->ClearText();
        } else {
            if (phone->Empty() || code->Empty()) {
                say(wxString::FromUTF8("请输入手机号和验证码"), 1);
                return;
            }
            send({{"action", "login"}, {"phone", phone->Value().ToStdString()}, {"code", code->Value().ToStdString()}});
            code->ClearText();
        }
    }
    void update_avatar()
    {
        if (!avatar_image || !avatar_letter) return;
        const bool usable = avatar_.rfind("https://", 0) == 0 &&
                            avatar_.find("avatar_default") == std::string::npos;
        if (!usable) {
            avatar_image->Hide();
            avatar_letter->Show();
            avatar_loaded_.clear();
            return;
        }
        if (avatar_ == avatar_loaded_ && avatar_image->GetBitmap().IsOk()) {
            avatar_image->Show();
            avatar_letter->Hide();
            return;
        }
        const wxString base = wxFileName::GetTempDir() + wxFILE_SEP_PATH +
                              wxString::Format("ff_avatar_%llu", (unsigned long long)wxGetProcessId());
        const wxString webp = base + ".webp";
        const wxString png  = base + ".png";
        const wxString url  = wxString::FromUTF8(avatar_.c_str());
        if (url.Find('\'') != wxNOT_FOUND || url.Find('"') != wxNOT_FOUND) return;
        const wxString cmd = "curl -sS -m 8 -o '" + webp + "' '" + url + "' && /usr/sbin/magick '" + webp + "' -resize 112x112^ -gravity center -extent 112x112 '" + png + "'";
        const int rc = [&]() { auto u = cmd.utf8_str(); FILE* p = ::popen(u.data(), "r"); return p ? ::pclose(p) : -1; }();
        if (rc != 0) return;
        wxImage img(png, wxBITMAP_TYPE_PNG);
        if (!img.IsOk()) return;
        img.Rescale(56, 56, wxIMAGE_QUALITY_HIGH);
        avatar_image->SetBitmap(wxBitmap(img));
        avatar_image->Show();
        avatar_letter->Hide();
        avatar_loaded_ = avatar_;
    }
    void controls()
    {
        card->Show(!authenticated);
        session_card->Show(authenticated);
        update_avatar();
        // The device list is a first-class cloud page, not a hidden diagnostic.
        devices->Show(authenticated && show_devices);
        retry->Show(!worker);
        if (authenticated) {
            phone->ClearText();
            code->ClearText();
            password->ClearText();
        }
        const std::string initial = flash_ui::first_utf8_glyph(nick_);
        if (name_label)
            name_label->SetLabel(wxString::FromUTF8(nick_.empty() ? "闪铸云账号" : nick_.c_str()));
        if (avatar_letter)
            avatar_letter->SetLabel(wxString::FromUTF8(initial.empty() ? "F" : initial.c_str()));
        if (session_card)
            session_card->Layout();
        card->Layout();
        Layout();
        login->Enable(ready && !busy && !authenticated);
        login->SetLabel(busy && !authenticated ? wxString::FromUTF8("正在登录…") : wxString::FromUTF8("登录"));
        password->Input()->Enable(!busy);
        phone->Input()->Enable(!busy);
        code->Input()->Enable(!busy);
        update_sms_button();
        refresh->Enable(ready && !busy && authenticated);
        logout->Enable(ready && !busy && authenticated);
    }
    void send(nlohmann::json request)
    {
        if (!permitted()) {
            Stop();
            denied();
            return;
        }
        if (!worker || !ready || busy)
            return;
        auto data = request.dump() + "\n";
        worker->GetOutputStream()->Write(data.data(), data.size());
        busy = true;
        controls();
        say(wxString::FromUTF8("正在请求闪铸云…"));
    }
    void poll()
    {
        if (sms_waiting)
            update_sms_button();
        if (!permitted()) {
            Stop();
            denied();
            return;
        }
        if (!worker)
            return;
        // Drain diagnostics without exposing SDK messages or credentials in the UI.
        if (worker->IsErrorAvailable()) {
            char bytes[1024];
            worker->GetErrorStream()->Read(bytes, sizeof bytes);
        }
        while (worker && worker->IsInputAvailable()) {
            char bytes[1024];
            auto* in = worker->GetInputStream();
            in->Read(bytes, sizeof bytes);
            if (!in->LastRead())
                break;
            buffer.append(bytes, in->LastRead());
            if (buffer.size() > 1048576) {
                Stop();
                say("SDK response exceeded limit", 1);
                return;
            }
            size_t end;
            while ((end = buffer.find('\n')) != std::string::npos) {
                auto line = buffer.substr(0, end);
                buffer.erase(0, end + 1);
                if (line.rfind("MC_FLASH ", 0) != 0)
                    continue;
                auto reply = nlohmann::json::parse(line.substr(9), nullptr, false);
                if (!reply.is_object())
                    continue;
                try {
                    if (reply.value("event", std::string()) == "ready") {
                        ready = true;
                        say("");
                        // The worker may have restored a saved session before ready;
                        // probe it so both the pane and the sidebar reflect sign-in.
                        status_probe = true;
                        busy = true;
                        controls();
                        auto probe = std::string("{\"action\":\"status\"}\n");
                        worker->GetOutputStream()->Write(probe.data(), probe.size());
                        continue;
                    } else {
                        const bool from_probe = status_probe;
                        status_probe = false;
                        busy = false;
                        authenticated = reply.value("authenticated", false);
                        if (auth_changed)
                            auth_changed(authenticated);
                        if (authenticated && reply.contains("user") && reply["user"].is_object()) {
                            const auto& u = reply["user"];
                            nick_    = u.value("name", std::string());
                            avatar_  = u.value("avatar", std::string());
                            account_ = u.value("uid", std::string());
                            if (user_changed)
                                user_changed(nick_, avatar_, account_);
                            controls();
                        }
                        const bool ok = reply.value("ok", true);
                        const wxString msg = wxString::FromUTF8(reply.value("message", std::string()).c_str());
                        if (authenticated)
                            say(from_probe ? wxString() : (msg.empty() ? wxString::FromUTF8("登录成功") : msg), 2);
                        else if (reply.contains("message") && !from_probe)
                            say(msg, ok ? 0 : 1);
                        if (!authenticated && ok && reply.contains("message") &&
                            reply.value("message", std::string()) == "已退出登录") {
                            nick_.clear();
                            account_.clear();
                            avatar_.clear();
                            tabs->SetActive(0);
                            use_password = true;
                            pw_panel->Show(true);
                            sms_panel->Show(false);
                        }
                        if (reply.contains("devices") && reply["devices"].is_array()) {
                            devices->Clear();
                            for (const auto& d : reply["devices"]) {
                                auto row = d.value("name", std::string()) + "   " + d.value("model", std::string()) + "   " +
                                           d.value("status", std::string());
                                devices->Append(wxString::FromUTF8(row.c_str()));
                            }
                        }
                    }
                } catch (const nlohmann::json::exception&) {
                    Stop();
                    say("Invalid SDK response", 1);
                    return;
                }
                controls();
            }
        }
    }

public:
    FlashPane(wxWindow* parent,
              const wxString& executable,
              const wxString& lib,
              const wxString& dat,
              const wxString& conf,
              std::function<bool()> check,
              std::function<void()> close, std::function<void(bool)> auth = {},
              std::function<void(const std::string&, const std::string&, const std::string&)> user = {})
        : wxPanel(parent), binary(executable), library(lib), settings(dat), config(conf), permitted(check), denied(close),
          auth_changed(std::move(auth)), user_changed(std::move(user))
    {
        SetBackgroundColour(flash_ui::kPaneBg);
        auto* root = new wxBoxSizer(wxVERTICAL);
        SetSizer(root);

        // ---- Login card ----
        card = new flash_ui::RoundedPanel(this, flash_ui::kCardBg, flash_ui::kCardBorder, 18);
        auto* form = new wxBoxSizer(wxVERTICAL);
        card->SetSizer(form);
        card->SetMinSize(FromDIP(wxSize(460, -1)));
        const int pad = FromDIP(36);

        auto* brand = new wxStaticText(card, wxID_ANY, "FLASHFORGE");
        brand->SetForegroundColour(flash_ui::kAccent);
        brand->SetFont(font_delta(1, true));
        form->Add(brand, 0, wxLEFT | wxRIGHT | wxTOP, pad);

        auto* title = new wxStaticText(card, wxID_ANY, wxString::FromUTF8("登录闪铸账号"));
        title->SetForegroundColour(flash_ui::kText);
        title->SetFont(font_delta(7, true));
        form->Add(title, 0, wxLEFT | wxRIGHT | wxTOP, pad);

        auto* subtitle = new wxStaticText(card, wxID_ANY, wxString::FromUTF8("登录后同步你的闪铸设备与打印任务"));
        subtitle->SetForegroundColour(flash_ui::kMuted);
        subtitle->SetFont(font_delta(-1));
        form->Add(subtitle, 0, wxLEFT | wxRIGHT | wxTOP, pad);

        tabs = new flash_ui::SegmentedTabs(card, wxString::FromUTF8("密码登录"), wxString::FromUTF8("验证码登录"), [this](int idx) {
            set_mode(idx == 0);
        });
        form->Add(tabs, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, pad);
        form->AddSpacer(FromDIP(22));

        auto* account_label = new wxStaticText(card, wxID_ANY, wxString::FromUTF8("账号"));
        account_label->SetForegroundColour(flash_ui::kMuted);
        account_label->SetFont(font_delta(-1));
        form->Add(account_label, 0, wxLEFT | wxRIGHT, pad);
        phone = new flash_ui::RoundedField(card);
        phone->Name("flash-phone");
        phone->Hint(wxString::FromUTF8("手机号 / 邮箱"));
        phone->Limit(128);
        phone->Enter([this]() {
            if (use_password)
                password->FocusEdit();
            else
                do_login();
        });
        form->AddSpacer(FromDIP(8));
        form->Add(phone, 0, wxEXPAND | wxLEFT | wxRIGHT, pad);

        // Password row
        pw_panel = new wxPanel(card, wxID_ANY);
        pw_panel->SetBackgroundColour(flash_ui::kCardBg);
        auto* pw_sizer = new wxBoxSizer(wxVERTICAL);
        pw_panel->SetSizer(pw_sizer);
        auto* password_label = new wxStaticText(pw_panel, wxID_ANY, wxString::FromUTF8("密码"));
        password_label->SetForegroundColour(flash_ui::kMuted);
        password_label->SetFont(font_delta(-1));
        pw_sizer->Add(password_label, 0, wxTOP, FromDIP(16));
        password = new flash_ui::RoundedField(pw_panel, wxTE_PASSWORD | wxTE_PROCESS_ENTER);
        password->Name("flash-password");
        password->Hint(wxString::FromUTF8("请输入密码"));
        password->Limit(128);
        password->Enter([this]() { do_login(); });
        pw_sizer->AddSpacer(FromDIP(8));
        pw_sizer->Add(password, 0, wxEXPAND);
        form->Add(pw_panel, 0, wxEXPAND | wxLEFT | wxRIGHT, pad);

        // SMS code row
        sms_panel = new wxPanel(card, wxID_ANY);
        sms_panel->SetBackgroundColour(flash_ui::kCardBg);
        auto* sms_sizer = new wxBoxSizer(wxVERTICAL);
        sms_panel->SetSizer(sms_sizer);
        auto* code_label = new wxStaticText(sms_panel, wxID_ANY, wxString::FromUTF8("验证码"));
        code_label->SetForegroundColour(flash_ui::kMuted);
        code_label->SetFont(font_delta(-1));
        sms_sizer->Add(code_label, 0, wxTOP, FromDIP(16));
        auto* row = new wxBoxSizer(wxHORIZONTAL);
        code = new flash_ui::RoundedField(sms_panel, wxTE_PROCESS_ENTER);
        code->Name("flash-code");
        code->Hint(wxString::FromUTF8("短信验证码"));
        code->Limit(12);
        code->Enter([this]() { do_login(); });
        sms = new flash_ui::RoundedButton(sms_panel, wxString::FromUTF8("获取验证码"), flash_ui::RoundedButton::Secondary);
        sms->SetName("flash-sms");
        sms->SetMinSize(FromDIP(wxSize(122, 46)));
        row->Add(code, 1, wxEXPAND | wxRIGHT, FromDIP(10));
        row->Add(sms, 0, wxEXPAND);
        sms_sizer->AddSpacer(FromDIP(8));
        sms_sizer->Add(row, 0, wxEXPAND);
        form->Add(sms_panel, 0, wxEXPAND | wxLEFT | wxRIGHT, pad);

        login = new flash_ui::RoundedButton(card, wxString::FromUTF8("登录"), flash_ui::RoundedButton::Primary, 11);
        login->SetName("flash-login");
        form->AddSpacer(FromDIP(26));
        form->Add(login, 0, wxEXPAND | wxLEFT | wxRIGHT, pad);
        auto* footer = new wxStaticText(card, wxID_ANY, wxString::FromUTF8("通过闪铸官方 SDK 登录 · 登录状态会自动保存"));
        footer->SetForegroundColour(flash_ui::kFaint);
        footer->SetFont(font_delta(-2));
        form->Add(footer, 0, wxALIGN_CENTER_HORIZONTAL | wxLEFT | wxRIGHT | wxTOP | wxBOTTOM, pad);

        // ---- Signed-in card ----
        session_card = new flash_ui::RoundedPanel(this, flash_ui::kCardBg, flash_ui::kCardBorder, 18);
        auto* sc = new wxBoxSizer(wxVERTICAL);
        session_card->SetSizer(sc);
        session_card->SetMinSize(FromDIP(wxSize(460, -1)));
        const int spad = FromDIP(36);
        auto* who = new wxBoxSizer(wxHORIZONTAL);
        auto* avatar = new flash_ui::RoundedPanel(session_card, flash_ui::kAccent, wxNullColour, 28);
        avatar->SetMinSize(FromDIP(wxSize(56, 56)));
        auto* av = new wxBoxSizer(wxVERTICAL);
        avatar->SetSizer(av);
        avatar_letter = new wxStaticText(avatar, wxID_ANY, "F");
        avatar_letter->SetForegroundColour(*wxWHITE);
        avatar_letter->SetFont(font_delta(8, true));
        av->Add(avatar_letter, 0, wxALIGN_CENTER);
        avatar_image = new wxStaticBitmap(avatar, wxID_ANY, wxNullBitmap);
        avatar_image->SetMinSize(FromDIP(wxSize(56, 56)));
        avatar_image->Hide();
        av->Add(avatar_image, 0, wxALIGN_CENTER);
        who->Add(avatar, 0, wxALIGN_CENTER_VERTICAL | wxRIGHT, FromDIP(16));
        auto* who_text = new wxBoxSizer(wxVERTICAL);
        name_label = new wxStaticText(session_card, wxID_ANY, wxString::FromUTF8("闪铸云账号"));
        name_label->SetForegroundColour(flash_ui::kText);
        name_label->SetFont(font_delta(3, true));
        auto* conn = new wxStaticText(session_card, wxID_ANY, wxString::FromUTF8("已登录 · 闪铸云"));
        conn->SetForegroundColour(flash_ui::kMuted);
        conn->SetFont(font_delta(-1));
        who_text->Add(name_label, 0);
        who_text->Add(conn, 0, wxTOP, FromDIP(4));
        who->Add(who_text, 1, wxALIGN_CENTER_VERTICAL);
        sc->Add(who, 0, wxEXPAND | wxLEFT | wxRIGHT | wxTOP, spad);

        auto* actions = new wxBoxSizer(wxHORIZONTAL);
        refresh = new flash_ui::RoundedButton(session_card, wxString::FromUTF8("刷新设备"), flash_ui::RoundedButton::Secondary);
        logout  = new flash_ui::RoundedButton(session_card, wxString::FromUTF8("退出登录"), flash_ui::RoundedButton::Danger);
        actions->Add(refresh, 1, wxEXPAND | wxRIGHT, FromDIP(10));
        actions->Add(logout, 1, wxEXPAND);
        sc->AddSpacer(FromDIP(26));
        sc->Add(actions, 0, wxEXPAND | wxLEFT | wxRIGHT | wxBOTTOM, spad);

        // ---- Chrome around the cards ----
        retry = new flash_ui::RoundedButton(this, wxString::FromUTF8("重新连接"), flash_ui::RoundedButton::Secondary);
        retry->SetMinSize(FromDIP(wxSize(140, 40)));
        status = new wxStaticText(this, wxID_ANY, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxALIGN_CENTER_HORIZONTAL);
        status->SetName("flash-status");
        status->SetForegroundColour(flash_ui::kMuted);
        status->SetFont(font_delta(-1));
        status->SetMinSize(FromDIP(wxSize(460, -1)));
        devices = new wxListBox(this, wxID_ANY);
        devices->SetName("flash-devices");
        devices->Hide();

        root->AddStretchSpacer(1);
        root->Add(card, 0, wxALIGN_CENTER_HORIZONTAL);
        root->Add(session_card, 0, wxALIGN_CENTER_HORIZONTAL);
        root->Add(status, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, FromDIP(14));
        root->Add(retry, 0, wxALIGN_CENTER_HORIZONTAL | wxTOP, FromDIP(12));
        root->Add(devices, 4, wxEXPAND | wxALL, FromDIP(16));
        root->AddStretchSpacer(1);
        pw_panel->Show(true);
        sms_panel->Show(false);

        login->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { do_login(); });
        sms->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) {
            if (phone->Empty()) {
                say(wxString::FromUTF8("请填写手机号"), 1);
                phone->FocusEdit();
                return;
            }
            if (wxMessageBox(wxString::FromUTF8("向所填手机号申请一条闪铸验证码？"), "MultiCloud", wxYES_NO | wxICON_QUESTION, this) !=
                wxYES)
                return;
            send({{"action", "send_sms"}, {"phone", phone->Value().ToStdString()}});
            start_sms_cooldown();
        });
        refresh->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { send({{"action", "refresh"}}); });
        logout->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Logout(); });
        retry->Bind(wxEVT_BUTTON, [this](wxCommandEvent&) { Open(false); });
        Bind(wxEVT_TIMER, [this](wxTimerEvent&) { poll(); }, timer.GetId());
        Bind(wxEVT_END_PROCESS, [this](wxProcessEvent& e) {
            if (worker && worker->GetPid() == e.GetPid()) {
                delete worker;
                worker = nullptr;
                Stop();
                controls();
                say(wxString::FromUTF8("闪铸云组件已退出，请重试"), 1);
            }
        });
        controls();
    }
    bool authenticated_now() const { return authenticated; }
    void Resync() { if (authenticated) send(nlohmann::json{{"action", "status"}}); }
    // Sidebar sign-out: the worker clears and deletes the persisted session. If the
    // worker is not up yet, drop the session file and clear the UI directly.
    void Logout()
    {
        if (worker && ready && authenticated) {
            // Write directly so a sign-out request is never dropped while another
            // request (e.g. a device refresh) is still in flight.
            auto data = nlohmann::json{{"action", "logout"}}.dump() + "\n";
            worker->GetOutputStream()->Write(data.data(), data.size());
            busy = true;
            controls();
            say(wxString::FromUTF8("正在退出登录…"));
            return;
        }
        Stop();
        wxRemoveFile(wxFileName(config).GetPath() + wxFILE_SEP_PATH + "flashforge_session.json");
        if (auth_changed) auth_changed(false);
    }
    void Open(bool devicesPage)
    {
        if (!permitted()) {
            Stop();
            denied();
            return;
        }
        show_devices = devicesPage;
        Show();
        if (!worker) {
            const wchar_t* args[] = {binary.wc_str(), library.wc_str(), settings.wc_str(), L"--ipc", config.wc_str(), nullptr};
            worker                = new wxProcess(this);
            worker->Redirect();
            if (wxExecute(args, wxEXEC_ASYNC, worker) <= 0) {
                delete worker;
                worker = nullptr;
                say(wxString::FromUTF8("闪铸 SDK 无法启动"), 1);
                return;
            }
            controls();
            timer.Start(100);
        }
        if (devicesPage && authenticated) {
            controls();
            send({{"action", "refresh"}});
            devices->SetFocus();
        }
        else if (use_password)
            password->FocusEdit();
        else
            phone->FocusEdit();
    }
    void Stop()
    {
        timer.Stop();
        if (worker) {
            auto* old = worker;
            worker    = nullptr;
            old->CloseOutput();
            old->Detach();
        }
        ready = busy = authenticated = false;
        show_devices = false;
        if (auth_changed) auth_changed(false);
        buffer.clear();
        code->ClearText();
        phone->ClearText();
        password->ClearText();
        devices->Clear();
        controls();
    }
    ~FlashPane() override { Stop(); }
};

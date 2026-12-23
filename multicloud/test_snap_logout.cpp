// SPDX-License-Identifier: AGPL-3.0-only
// Regression: Snapmaker logout must release snapmaker.lock so the next login can start.
#include "SnapPane.hpp"
#include <wx/app.h>
#include <wx/frame.h>
#include <wx/timer.h>
#include <wx/stattext.h>
#include <cstdio>

class Check : public wxApp {
    wxTimer watchdog{this};
    SnapPane* pane = nullptr;
    int loads = 0;
    int phase = 0;

public:
    bool OnInit() override {
        auto* frame = new wxFrame(nullptr, wxID_ANY, "Snapmaker logout regression");
        pane = new SnapPane(frame, argv[1], argv[2], [] { return true; }, [this] { ExitMainLoop(); });
        frame->SetClientSize(1100, 720);
        frame->Show();
        Bind(wxEVT_WEBVIEW_LOADED, [this](wxWebViewEvent& e) {
            if (!e.GetURL().StartsWith("http://127.0.0.1:")) return;
            ++loads;
            if (loads == 1) {
                std::puts("first gateway page loaded");
                CallAfter([this] {
                    std::puts("logging out");
                    pane->Logout();
                    CallAfter([this] {
                        std::puts("reopening after logout");
                        pane->Open(false);
                    });
                });
            } else if (loads >= 2) {
                std::puts("gateway page reloaded after logout");
                ExitMainLoop();
            }
        });
        watchdog.SetOwner(this);
        Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
            std::puts("timeout: next login did not load");
            ExitMainLoop();
        });
        watchdog.StartOnce(30000);
        pane->Open(false);
        return true;
    }
    int OnRun() override {
        wxApp::OnRun();
        return loads >= 2 ? 0 : 1;
    }
};
wxIMPLEMENT_APP(Check);
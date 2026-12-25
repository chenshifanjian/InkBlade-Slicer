// SPDX-License-Identifier: AGPL-3.0-only
#include "FlashforgeCloudServiceAgent.hpp"

#include "nlohmann/json.hpp"

#include <fstream>
#include <wx/stdpaths.h>
#include <wx/filename.h>
#include <wx/utils.h>

namespace Slic3r {

namespace {
constexpr const char* AGENT_ID = "flashforge";

// The FlashPane worker persists the vendor session here; the homepage sidebar reads
// the same snapshot on startup so the signed-in row survives an app restart.
nlohmann::json load_session(const std::string& config_dir)
{
    if (config_dir.empty()) return {};
    std::ifstream in(config_dir + "/flashforge_session.json");
    if (!in) return {};
    nlohmann::json j = nlohmann::json::parse(in, nullptr, false);
    if (j.is_discarded() || !j.is_object()) return {};
    if (!j.contains("refresh_token") || !j["refresh_token"].is_string() || j["refresh_token"].get<std::string>().empty())
        return {};
    return j;
}

std::string session_text(const nlohmann::json& j, const char* key)
{
    auto it = j.find(key);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : std::string();
}
}

FlashforgeCloudServiceAgent::FlashforgeCloudServiceAgent(std::string log_dir) : log_dir_(std::move(log_dir)) {}

std::string FlashforgeCloudServiceAgent::get_id() const { return AGENT_ID; }

int FlashforgeCloudServiceAgent::start()
{
    static bool started = false;
    if (started) return 0;
    started = true;
    const wxFileName exe(wxStandardPaths::Get().GetExecutablePath());
    wxFileName script(exe.GetPath() + "/../multicloud/flash_control.py");
    script.Normalize(wxPATH_NORM_DOTS);
    if (script.FileExists()) {
        const wxString cmd = wxString::Format("/usr/bin/python3 \"%s\" >/dev/null 2>&1", script.GetFullPath());
        wxExecute(cmd, wxEXEC_ASYNC | wxEXEC_NOHIDE);
    }
    return 0;
}

int FlashforgeCloudServiceAgent::set_config_dir(std::string config_dir)
{
    config_dir_ = std::move(config_dir);
    return 0;
}

std::string FlashforgeCloudServiceAgent::get_version() { return "0.0.1"; }

bool FlashforgeCloudServiceAgent::is_user_login()
{
    // Reflect the persisted session until the FlashPane worker takes over and
    // refreshes/revokes it (it clears the file on logout).
    return !load_session(config_dir_).is_null();
}

int FlashforgeCloudServiceAgent::change_user(std::string /*user_info*/) { return 0; }

int FlashforgeCloudServiceAgent::user_logout(bool /*request*/) { return 0; }

std::string FlashforgeCloudServiceAgent::get_user_id()
{
    return session_text(load_session(config_dir_), "uid");
}

std::string FlashforgeCloudServiceAgent::get_user_name()
{
    const auto j = load_session(config_dir_);
    const std::string n = session_text(j, "name");
    return n.empty() ? std::string("Flashforge") : n;
}

std::string FlashforgeCloudServiceAgent::get_user_nickname() { return get_user_name(); }

std::string FlashforgeCloudServiceAgent::get_user_avatar()
{
    return session_text(load_session(config_dir_), "avatar");
}

std::string FlashforgeCloudServiceAgent::build_login_info()
{
    nlohmann::json j;
    j["command"] = "studio_flashforge_userlogin";
    j["data"] = {{"avatar", get_user_avatar()}, {"name", get_user_name()}, {"account", get_user_id()}};
    return j.dump();
}

std::string FlashforgeCloudServiceAgent::build_login_cmd() { return build_login_info(); }

std::string FlashforgeCloudServiceAgent::build_logout_cmd()
{
    nlohmann::json j;
    j["command"] = "studio_flashforge_useroffline";
    j["data"] = nlohmann::json::object();
    return j.dump();
}

std::string FlashforgeCloudServiceAgent::get_cloud_login_url(const std::string& /*language*/)
{
    // Flashforge authentication is SDK-native (SMS), handled by FlashPane.
    return {};
}

std::string FlashforgeCloudServiceAgent::get_cloud_service_host() { return {}; }

int FlashforgeCloudServiceAgent::connect_server() { return 0; }

bool FlashforgeCloudServiceAgent::is_server_connected() { return false; }

int FlashforgeCloudServiceAgent::refresh_connection() { return -1; }

int FlashforgeCloudServiceAgent::get_user_print_info(unsigned int* http_code, std::string* http_body)
{
    if (http_code) *http_code = 0;
    if (!http_body) return -1;
    const auto j = load_session(config_dir_);
    if (j.is_null()) {
        *http_body = "{\"devices\":[]}";
        return -1;
    }
    nlohmann::json out;
    out["devices"] = j.contains("devices") && j["devices"].is_array() ? j["devices"] : nlohmann::json::array();
    *http_body = out.dump();
    return 0;
}

} // namespace Slic3r
// SPDX-License-Identifier: AGPL-3.0-only
#include "SnapmakerCloudServiceAgent.hpp"

#include "Http.hpp"

#include "nlohmann/json.hpp"

#include <boost/log/trivial.hpp>

#include <algorithm>
#include <cctype>
#include <fstream>

namespace Slic3r {

// State written by multicloud/cloud_panel.py after it starts the vendor gateway.
// The gateway owns the account session, so the agent only mirrors it.
struct SnapmakerCloudServiceAgent::State {
    std::string base_url;
    std::string token;
    std::string nickname;
    std::string account;
    bool        loaded = false;
};

namespace {

constexpr const char* AGENT_ID = "snapmaker_cloud";

std::string get_string(const nlohmann::json& j, const char* key)
{
    if (!j.is_object()) return {};
    auto it = j.find(key);
    return (it != j.end() && it->is_string()) ? it->get<std::string>() : std::string{};
}

bool get_bool(const nlohmann::json& j, const char* key)
{
    if (!j.is_object()) return false;
    auto it = j.find(key);
    return (it != j.end() && it->is_boolean()) ? it->get<bool>() : false;
}

const nlohmann::json* get_object(const nlohmann::json& j, const char* key)
{
    if (!j.is_object()) return nullptr;
    auto it = j.find(key);
    return (it != j.end() && it->is_object()) ? &*it : nullptr;
}

// Synchronous GET against the loopback gateway. Never follows redirects, never
// touches the network beyond 127.0.0.1.
bool http_get(const std::string& url, std::string& body, unsigned& status)
{
    body.clear();
    status = 0;
    try {
        Http::get(url)
            .timeout_connect(3)
            .timeout_max(8)
            .on_complete([&](std::string b, unsigned s) { body = std::move(b); status = s; })
            .perform_sync();
    } catch (const std::exception& e) {
        BOOST_LOG_TRIVIAL(warning) << "SnapmakerCloudServiceAgent: GET " << url << " failed: " << e.what();
        return false;
    }
    return status == 200;
}

// The vendor gateway decrypts the vendor account payload for the homepage; the
// same decoded profile is served on loopback here. Returns false when the
// gateway is down or has no session yet.
bool fetch_profile(const SnapmakerCloudServiceAgent::State& s, nlohmann::json& out)
{
    if (s.base_url.empty()) return false;
    std::string body;
    unsigned    status = 0;
    if (!http_get(s.base_url + "/api/account/profile", body, status)) return false;
    auto j = nlohmann::json::parse(body, nullptr, false);
    if (j.is_discarded()) return false;
    const auto* data = get_object(j, "data");
    if (!data) return false;
    out = *data;
    return true;
}

bool profile_logged_in(const nlohmann::json& p)
{
    for (const char* key : {"is_login", "isLogin"}) {
        auto it = p.find(key);
        if (it == p.end()) continue;
        if (it->is_boolean()) return it->get<bool>();
        if (it->is_number()) return it->get<int>() != 0;
        if (it->is_string()) {
            std::string v = it->get<std::string>();
            for (char& c : v) c = (char) std::tolower((unsigned char) c);
            if (v == "true" || v == "1") return true;
        }
    }
    return false;
}

} // namespace

SnapmakerCloudServiceAgent::SnapmakerCloudServiceAgent(std::string log_dir) : log_dir_(std::move(log_dir)) {}

SnapmakerCloudServiceAgent::State& SnapmakerCloudServiceAgent::state()
{
    static SnapmakerCloudServiceAgent::State s;
    return s;
}

std::string SnapmakerCloudServiceAgent::get_id() const { return AGENT_ID; }

int SnapmakerCloudServiceAgent::start() { return 0; }

int SnapmakerCloudServiceAgent::set_config_dir(std::string config_dir)
{
    config_dir_ = std::move(config_dir);
    return 0;
}

std::string SnapmakerCloudServiceAgent::get_version() { return "0.0.1"; }

// ---------------------------------------------------------------------------
// State file
// ---------------------------------------------------------------------------
namespace {

void load_state_file(const std::string& config_dir, SnapmakerCloudServiceAgent::State& s)
{
    // The gateway may start after the agent was first queried (the panel writes
    // the file on open), so never cache a miss.
    if (config_dir.empty()) return;

    const std::string path = config_dir + "/snapmaker_gateway.json";
    std::ifstream     in(path);
    if (!in.is_open()) return;

    try {
        nlohmann::json j;
        in >> j;
        const std::string base = get_string(j, "base_url");
        if (base.empty()) return;
        s.base_url = base;
        s.token    = get_string(j, "token");
        s.nickname = get_string(j, "nickname");
        s.account  = get_string(j, "account");
        if (!s.base_url.empty() && s.base_url.back() == '/') s.base_url.pop_back();
        s.loaded = true;
    } catch (const std::exception& e) {
        BOOST_LOG_TRIVIAL(warning) << "SnapmakerCloudServiceAgent: bad state file " << path << ": " << e.what();
    }
}

} // namespace

bool SnapmakerCloudServiceAgent::is_user_login()
{
    State& s = state();
    load_state_file(config_dir_, s);
    if (s.base_url.empty()) return false;

    nlohmann::json profile;
    if (fetch_profile(s, profile) && profile_logged_in(profile)) {
        s.nickname = profile.value("nickname", s.nickname);
        s.account  = profile.value("account", s.account);
        return true;
    }

    std::string body; unsigned status = 0;
    if (!http_get(s.base_url + "/api/cache/all", body, status)) return false;
    try {
        auto j = nlohmann::json::parse(body);
        const auto* data = get_object(j, "data");
        if (!data) return false;
        const auto* identity = get_object(*data, "identity");
        // A populated identity means the gateway has an account session.
        return identity && !identity->empty();
    } catch (...) {
        return false;
    }
}

int SnapmakerCloudServiceAgent::change_user(std::string /*user_info*/)
{
    // The vendor CLI is the single source of truth for login; it is driven by
    // the web login page, not by the agent.
    return 0;
}

int SnapmakerCloudServiceAgent::user_logout(bool /*request*/) { return 0; }

std::string SnapmakerCloudServiceAgent::get_user_id()
{
    State& s = state();
    load_state_file(config_dir_, s);
    nlohmann::json profile;
    if (fetch_profile(s, profile) && profile_logged_in(profile)) {
        const std::string account = profile.value("account", std::string());
        if (!account.empty()) return account;
    }
    return s.account;
}

std::string SnapmakerCloudServiceAgent::get_user_name()
{
    State& s = state();
    load_state_file(config_dir_, s);
    nlohmann::json profile;
    if (fetch_profile(s, profile) && profile_logged_in(profile)) {
        const std::string name = profile.value("nickname", std::string());
        if (!name.empty()) return name;
    }
    return s.nickname.empty() ? "Snapmaker" : s.nickname;
}

std::string SnapmakerCloudServiceAgent::get_user_nickname() { return get_user_name(); }

std::string SnapmakerCloudServiceAgent::get_user_avatar()
{
    State& s = state();
    load_state_file(config_dir_, s);
    nlohmann::json profile;
    if (fetch_profile(s, profile) && profile_logged_in(profile))
        return profile.value("avatar", std::string());
    return {};
}

// ---------------------------------------------------------------------------
// Homepage login info
// ---------------------------------------------------------------------------
std::string SnapmakerCloudServiceAgent::build_login_info()
{
    nlohmann::json j;
    j["command"] = "studio_snapmaker_userlogin";
    j["data"] = {{"avatar", get_user_avatar()}, {"name", get_user_name()}, {"account", get_user_id()}};
    return j.dump();
}

std::string SnapmakerCloudServiceAgent::build_login_cmd() { return build_login_info(); }

std::string SnapmakerCloudServiceAgent::build_logout_cmd()
{
    nlohmann::json j;
    j["command"] = "studio_snapmaker_useroffline";
    j["data"] = nlohmann::json::object();
    return j.dump();
}

std::string SnapmakerCloudServiceAgent::get_cloud_login_url(const std::string& /*language*/)
{
    State& s = state();
    load_state_file(config_dir_, s);
    if (s.base_url.empty()) return {};
    return s.base_url + "/web/flutter_web/home?locale=zh-CN&dark_model=1";
}

std::string SnapmakerCloudServiceAgent::get_cloud_service_host()
{
    State& s = state();
    load_state_file(config_dir_, s);
    return s.base_url;
}

// ---------------------------------------------------------------------------
// Connectivity
// ---------------------------------------------------------------------------
int SnapmakerCloudServiceAgent::connect_server() { return 0; }

bool SnapmakerCloudServiceAgent::is_server_connected()
{
    State& s = state();
    load_state_file(config_dir_, s);
    if (s.base_url.empty()) return false;
    std::string body; unsigned status = 0;
    return http_get(s.base_url + "/api/health", body, status);
}

int SnapmakerCloudServiceAgent::refresh_connection() { return is_server_connected() ? 0 : -1; }

// ---------------------------------------------------------------------------
// Device list
// ---------------------------------------------------------------------------
int SnapmakerCloudServiceAgent::get_user_print_info(unsigned int* http_code, std::string* http_body)
{
    if (http_code) *http_code = 0;
    if (!http_body) return -1;

    State& s = state();
    load_state_file(config_dir_, s);
    if (s.base_url.empty()) return -1;

    std::string body; unsigned status = 0;
    if (!http_get(s.base_url + "/api/cache/all", body, status)) {
        if (http_code) *http_code = status;
        return -1;
    }
    if (http_code) *http_code = status;

    nlohmann::json devices = nlohmann::json::array();
    try {
        auto j = nlohmann::json::parse(body);
        const auto* data = get_object(j, "data");
        if (!data) return -1;

        const std::string sn   = get_string(*data, "sn");
        const bool        conn = get_bool(*data, "current");
        const auto*       conn_obj = get_object(*data, "connection");
        const bool        online   = conn_obj ? get_bool(*conn_obj, "connected") : conn;

        const auto* identity = get_object(*data, "identity");
        std::string name;
        if (identity) {
            name = get_string(*identity, "name");
            if (name.empty()) name = get_string(*identity, "device_name");
        }

        const auto* info = get_object(*data, "info");
        std::string model;
        if (info) {
            const auto* product = get_object(*info, "product");
            if (product) model = get_string(*product, "machine_type");
            if (model.empty() && identity) model = get_string(*identity, "productName");
        }

        const auto* objects = get_object(*data, "objects");
        const bool  has_objects = objects && !objects->empty();

        // Only report a device when the gateway actually has one connected.
        if (!sn.empty() && (online || has_objects)) {
            devices.push_back({
                {"dev_id", sn},
                {"dev_name", name.empty() ? "Snapmaker" : name},
                {"dev_online", online},
                {"dev_model_name", model},
                {"dev_product_name", model},
                {"task_status", online ? "idle" : "offline"},
            });
        }
    } catch (const std::exception& e) {
        BOOST_LOG_TRIVIAL(warning) << "SnapmakerCloudServiceAgent: bad cache json: " << e.what();
        return -1;
    }

    // /api/cache/all only carries the currently selected device. The gateway also
    // exposes every bound device on /api/devices; merge those so a U1 that is not
    // selected still appears in the device dropdown.
    std::string list_body; unsigned list_status = 0;
    if (http_get(s.base_url + "/api/devices", list_body, list_status)) {
        try {
            auto list = nlohmann::json::parse(list_body);
            auto arr = list.find("devices");
            if (arr != list.end() && arr->is_array()) {
                for (const auto& d : *arr) {
                    if (!d.is_object()) continue;
                    const std::string sn = get_string(d, "sn");
                    if (sn.empty()) continue;
                    bool exists = false;
                    for (const auto& item : devices) {
                        if (item.is_object() && item.value("dev_id", std::string()) == sn) { exists = true; break; }
                    }
                    if (exists) continue;
                    const std::string name = get_string(d, "name");
                    const std::string type = get_string(d, "type");
                    const bool online = d.value("online", 0) != 0 ||
                                        get_string(d, "online_state") == "online";
                    devices.push_back({
                        {"dev_id", sn},
                        {"dev_name", name.empty() ? "Snapmaker" : name},
                        {"dev_online", online},
                        {"dev_model_name", name.empty() ? type : name},
                        {"dev_product_name", name.empty() ? type : name},
                        {"task_status", online ? "idle" : "offline"},
                    });
                }
            }
        } catch (const std::exception& e) {
            BOOST_LOG_TRIVIAL(warning) << "SnapmakerCloudServiceAgent: bad device list: " << e.what();
        }
    }

    nlohmann::json out;
    out["devices"] = devices;
    *http_body = out.dump();
    return 0;
}

} // namespace Slic3r
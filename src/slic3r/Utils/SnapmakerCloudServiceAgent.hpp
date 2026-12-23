// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "MultiCloudCloudAgentBase.hpp"

#include <mutex>
#include <string>

namespace Slic3r {

/**
 * SnapmakerCloudServiceAgent - Snapmaker cloud account + device list.
 *
 * The vendor ships a local gateway (snapmaker_control_linux_x64) that owns the
 * account session and exposes a read-only HTTP snapshot:
 *
 *   GET /api/account      -> { is_login, userid, nickname, account, email, token }
 *   GET /api/cache/all    -> { data: { info: {...}, objects: {...} } }
 *   GET /api/health       -> { status: "ok", server_url: { base_url } }
 *
 * The gateway is started by multicloud/cloud_panel.py, which also writes a small
 * state file with the discovered base URL and the session token. This agent reads
 * that file; it never issues login/logout itself (the CLI is the single source of
 * truth for the session).
 */
class SnapmakerCloudServiceAgent final : public MultiCloudCloudAgentBase {
public:
    explicit SnapmakerCloudServiceAgent(std::string log_dir);
    ~SnapmakerCloudServiceAgent() override = default;

    // ---- identity / lifecycle -------------------------------------------------
    std::string get_id() const override;
    int         start() override;
    int         set_config_dir(std::string config_dir) override;
    std::string get_version() override;

    // ---- session --------------------------------------------------------------
    bool        is_user_login() override;
    int         change_user(std::string user_info) override;
    int         user_logout(bool request = false) override;
    std::string get_user_id() override;
    std::string get_user_name() override;
    std::string get_user_nickname() override;
    std::string get_user_avatar() override;

    // ---- homepage login info --------------------------------------------------
    std::string build_login_cmd() override;
    std::string build_logout_cmd() override;
    std::string build_login_info() override;
    std::string get_cloud_login_url(const std::string& language = "") override;
    std::string get_cloud_service_host() override;

    // ---- connectivity ---------------------------------------------------------
    int  connect_server() override;
    bool is_server_connected() override;
    int  refresh_connection() override;

    // ---- device list (the contract DeviceManager parses) ----------------------
    int get_user_print_info(unsigned int* http_code, std::string* http_body) override;

    // Public so the file-loading helper can name it; fields stay implementation detail.
    struct State;

private:
    State& state();

    std::string log_dir_;
    std::string config_dir_;
    std::mutex  mutex_;
};

} // namespace Slic3r
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "MultiCloudCloudAgentBase.hpp"

#include <string>

namespace Slic3r {

/**
 * FlashforgeCloudServiceAgent - Flashforge cloud account + device list.
 *
 * Flashforge login is SDK-native (SMS code via libFlashNetwork), not a web page,
 * so this agent does not provide a cloud login URL. The homepage keeps using the
 * embedded native FlashPane for authentication.
 *
 * The device list is served from the same IPC worker the pane uses; the worker
 * already holds the SDK session, so no second login is performed here.
 */
class FlashforgeCloudServiceAgent final : public MultiCloudCloudAgentBase {
public:
    explicit FlashforgeCloudServiceAgent(std::string log_dir);
    ~FlashforgeCloudServiceAgent() override = default;

    std::string get_id() const override;
    int         start() override;
    int         set_config_dir(std::string config_dir) override;
    std::string get_version() override;

    bool        is_user_login() override;
    int         change_user(std::string user_info) override;
    int         user_logout(bool request = false) override;
    std::string get_user_id() override;
    std::string get_user_name() override;
    std::string get_user_nickname() override;
    std::string get_user_avatar() override;

    std::string build_login_cmd() override;
    std::string build_logout_cmd() override;
    std::string build_login_info() override;
    std::string get_cloud_login_url(const std::string& language = "") override;
    std::string get_cloud_service_host() override;

    int  connect_server() override;
    bool is_server_connected() override;
    int  refresh_connection() override;

    int get_user_print_info(unsigned int* http_code, std::string* http_body) override;

private:
    std::string log_dir_;
    std::string config_dir_;
};

} // namespace Slic3r
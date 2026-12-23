// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "MultiCloudPrinterAgentBase.hpp"

#include <string>

namespace Slic3r {

/**
 * SnapmakerCloudPrinterAgent - Snapmaker cloud device commands.
 *
 * Device state comes from the cloud agent (GET /api/cache/all). The web UI is
 * the vendor's own Flutter page served by the local gateway, which the Device
 * page embeds automatically through get_printer_web_url().
 */
class SnapmakerCloudPrinterAgent final : public MultiCloudPrinterAgentBase {
public:
    explicit SnapmakerCloudPrinterAgent(std::string log_dir);
    ~SnapmakerCloudPrinterAgent() override = default;

    static AgentInfo get_agent_info_static();
    AgentInfo        get_agent_info() override { return get_agent_info_static(); }

    void set_cloud_agent(std::shared_ptr<ICloudServiceAgent> cloud) override;
    int  send_message(std::string dev_id, std::string json_str, int qos, int flag) override;
    int  start_print(PrintParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn, OnWaitFn wait_fn) override;

    std::string get_printer_web_url(const std::string& dev_id) const override;

private:
    std::string log_dir_;
    std::shared_ptr<ICloudServiceAgent> cloud_;
};

} // namespace Slic3r
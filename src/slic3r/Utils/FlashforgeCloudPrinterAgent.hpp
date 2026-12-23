// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include "MultiCloudPrinterAgentBase.hpp"

#include <string>

namespace Slic3r {

/**
 * FlashforgeCloudPrinterAgent - Flashforge cloud device commands.
 *
 * Authentication is SDK-native and handled by FlashPane; this agent only
 * publishes the agent identity. Device commands and the web UI are wired once
 * the flash-cloud IPC worker is reachable from the agent layer.
 */
class FlashforgeCloudPrinterAgent final : public MultiCloudPrinterAgentBase {
public:
    explicit FlashforgeCloudPrinterAgent(std::string log_dir);
    ~FlashforgeCloudPrinterAgent() override = default;

    static AgentInfo get_agent_info_static();
    AgentInfo        get_agent_info() override { return get_agent_info_static(); }

    void set_cloud_agent(std::shared_ptr<ICloudServiceAgent> cloud) override;
    int  send_message(std::string dev_id, std::string json_str, int qos, int flag) override;
    int  start_print(PrintParams params, OnUpdateStatusFn update_fn, WasCancelledFn cancel_fn, OnWaitFn wait_fn) override;

private:
    std::string log_dir_;
    std::shared_ptr<ICloudServiceAgent> cloud_;
};

} // namespace Slic3r
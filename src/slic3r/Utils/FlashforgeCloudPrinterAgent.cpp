// SPDX-License-Identifier: AGPL-3.0-only
#include "FlashforgeCloudPrinterAgent.hpp"

namespace Slic3r {

FlashforgeCloudPrinterAgent::FlashforgeCloudPrinterAgent(std::string log_dir) : log_dir_(std::move(log_dir)) {}

AgentInfo FlashforgeCloudPrinterAgent::get_agent_info_static()
{
    return AgentInfo{"flashforge", "Flashforge", "0.0.1", "Flashforge cloud printer agent"};
}

void FlashforgeCloudPrinterAgent::set_cloud_agent(std::shared_ptr<ICloudServiceAgent> cloud) { cloud_ = std::move(cloud); }

int FlashforgeCloudPrinterAgent::send_message(std::string /*dev_id*/, std::string /*json_str*/, int /*qos*/, int /*flag*/)
{
    return -1;
}

int FlashforgeCloudPrinterAgent::start_print(PrintParams /*params*/, OnUpdateStatusFn /*update_fn*/,
                                             WasCancelledFn /*cancel_fn*/, OnWaitFn /*wait_fn*/)
{
    return -1;
}

} // namespace Slic3r
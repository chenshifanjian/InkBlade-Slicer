// SPDX-License-Identifier: AGPL-3.0-only
#include "SnapmakerCloudPrinterAgent.hpp"

#include "SnapmakerCloudServiceAgent.hpp"

#include <fstream>

namespace Slic3r {

namespace {

// Mirrors the cloud agent's state file; kept separate so the printer agent does
// not need to know the cloud agent's internals.
std::string read_base_url(const std::string& config_dir)
{
    if (config_dir.empty()) return {};
    std::ifstream in(config_dir + "/snapmaker_gateway.json");
    if (!in.is_open()) return {};
    std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    const std::string key = "\"base_url\"";
    auto pos = text.find(key);
    if (pos == std::string::npos) return {};
    pos = text.find('"', pos + key.size());
    if (pos == std::string::npos) return {};
    auto end = text.find('"', pos + 1);
    if (end == std::string::npos) return {};
    std::string url = text.substr(pos + 1, end - pos - 1);
    if (!url.empty() && url.back() == '/') url.pop_back();
    return url;
}

} // namespace

SnapmakerCloudPrinterAgent::SnapmakerCloudPrinterAgent(std::string log_dir) : log_dir_(std::move(log_dir)) {}

AgentInfo SnapmakerCloudPrinterAgent::get_agent_info_static()
{
    return AgentInfo{"snapmaker_cloud", "Snapmaker", "0.0.1", "Snapmaker cloud printer agent"};
}

void SnapmakerCloudPrinterAgent::set_cloud_agent(std::shared_ptr<ICloudServiceAgent> cloud) { cloud_ = std::move(cloud); }

int SnapmakerCloudPrinterAgent::send_message(std::string /*dev_id*/, std::string /*json_str*/, int /*qos*/, int /*flag*/)
{
    return -1;
}

int SnapmakerCloudPrinterAgent::start_print(PrintParams /*params*/, OnUpdateStatusFn /*update_fn*/,
                                            WasCancelledFn /*cancel_fn*/, OnWaitFn /*wait_fn*/)
{
    return -1;
}

std::string SnapmakerCloudPrinterAgent::get_printer_web_url(const std::string& /*dev_id*/) const
{
    // The gateway serves its own Flutter device page on the loopback port.
    // The cloud agent already resolved the base URL from the state file.
    if (!cloud_) return {};
    const std::string base = cloud_->get_cloud_service_host();
    if (base.empty()) return {};
    return base + "/web/flutter_web/device_control?locale=zh-CN&dark_model=1";
}

} // namespace Slic3r
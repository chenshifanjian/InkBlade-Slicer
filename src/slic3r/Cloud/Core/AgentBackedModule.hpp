// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "CloudModule.hpp"
#include "slic3r/Utils/ICloudServiceAgent.hpp"
#include "slic3r/Utils/NetworkAgent.hpp"
#include <nlohmann/json.hpp>

namespace Slic3r::Cloud {

// Shared JSON parsing for providers that expose devices through
// NetworkAgent::get_user_print_info(provider).
class AgentBackedModule : public IProviderModule {
public:
    explicit AgentBackedModule(std::string provider) : provider_(std::move(provider)) {}

    std::string id() const override { return provider_; }

    std::vector<Device> list_devices(NetworkAgent& agent) const override {
        unsigned    code = 0;
        std::string body;
        // These rows do not enter DeviceManager. Never invalidate native list requests.
        auto cloud = agent.get_cloud_agent(provider_);
        if (!cloud || cloud->get_user_print_info(&code, &body) != 0 || body.empty())
            return {};
        auto j = nlohmann::json::parse(body, nullptr, false);
        if (j.is_discarded() || !j.is_object())
            return {};
        auto it = j.find("devices");
        if (it == j.end() || !it->is_array())
            return {};
        std::vector<Device> out;
        for (const auto& d : *it) {
            if (!d.is_object())
                continue;
            Device dev;
            dev.id     = d.value("dev_id", d.value("name", std::string()));
            dev.name   = d.value("dev_name", d.value("name", std::string("Device")));
            dev.model  = d.value("dev_model_name", d.value("model", std::string()));
            dev.online = d.value("dev_online", false);
            if (d.contains("task_status") && d["task_status"].is_string())
                dev.task_status = d["task_status"].get<std::string>();
            if (!dev.id.empty())
                out.push_back(std::move(dev));
        }
        return out;
    }

private:
    std::string provider_;
};

} // namespace Slic3r::Cloud
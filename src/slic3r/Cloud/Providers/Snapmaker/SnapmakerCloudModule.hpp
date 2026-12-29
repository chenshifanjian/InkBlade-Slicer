// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "slic3r/Cloud/Core/AgentBackedModule.hpp"
#include <cstdlib>
#include <fstream>

namespace Slic3r::Cloud {

class SnapmakerCloudModule final : public AgentBackedModule {
public:
    SnapmakerCloudModule() : AgentBackedModule("snapmaker") {}
    std::string display_name() const override { return "快造云"; }
    int         order() const override { return 1; }

    std::string open_url(const Device& device) const override {
        const char* home = std::getenv("HOME");
        if (!home)
            return {};
        std::ifstream in(std::string(home) + "/.config/OrcaSlicer-MultiCloud/snapmaker_gateway.json");
        if (!in)
            return {};
        auto j = nlohmann::json::parse(in, nullptr, false);
        if (j.is_discarded() || !j.is_object())
            return {};
        std::string base = j.value("base_url", std::string());
        while (!base.empty() && base.back() == '/')
            base.pop_back();
        if (base.empty())
            return {};
        // Keep the requested name in the local fragment, outside HTTP logs.
        std::string encoded;
        constexpr char hex[] = "0123456789ABCDEF";
        for (unsigned char ch : device.name) {
            encoded += '%'; encoded += hex[ch >> 4]; encoded += hex[ch & 15];
        }
        return base + "/web/flutter_web/device_control?locale=zh-CN&dark_model=1#orca=" + encoded;
    }

    std::string login_command() const override { return "{\"command\":\"multicloud_snap_devices\"}"; }
    std::string logout_command() const override { return "{\"command\":\"multicloud_snap_logout\"}"; }
    std::string plugin_label() const override { return "快造云插件 · Gateway 官方设备页"; }
};

} // namespace Slic3r::Cloud
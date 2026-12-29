// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "slic3r/Cloud/Core/AgentBackedModule.hpp"
#include <cstdlib>
#include <fstream>

namespace Slic3r::Cloud {

class FlashforgeCloudModule final : public AgentBackedModule {
public:
    FlashforgeCloudModule() : AgentBackedModule("flashforge") {}
    std::string display_name() const override { return "闪铸云"; }
    int         order() const override { return 2; }
    std::string login_command() const override { return "{\"command\":\"multicloud_flash_devices\"}"; }
    std::string logout_command() const override { return "{\"command\":\"multicloud_flash_logout\"}"; }
    std::string plugin_label() const override { return "闪铸云插件 · FlashNetwork SDK 3.4.0"; }

    std::string open_url(const Device& device) const override {
        const char* home = std::getenv("HOME");
        if (!home)
            return {};
        std::ifstream in(std::string(home) + "/.config/OrcaSlicer-MultiCloud/flash_control.json");
        if (!in)
            return {};
        auto j = nlohmann::json::parse(in, nullptr, false);
        if (j.is_discarded() || !j.is_object())
            return {};
        auto url = j.value("url", std::string());
        if (url.empty() || device.id.empty()) return {};
        url += "?device=";
        constexpr char hex[] = "0123456789ABCDEF";
        for (unsigned char ch : device.id) {
            url += '%'; url += hex[ch >> 4]; url += hex[ch & 15];
        }
        return url;
    }
};

} // namespace Slic3r::Cloud
// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "slic3r/Cloud/Core/AgentBackedModule.hpp"

namespace Slic3r::Cloud {

class FlashforgeCloudModule final : public AgentBackedModule {
public:
    FlashforgeCloudModule() : AgentBackedModule("flashforge") {}
    std::string display_name() const override { return "闪铸云"; }
    int         order() const override { return 2; }
    std::string login_command() const override { return "{\"command\":\"multicloud_flash_devices\"}"; }
    std::string logout_command() const override { return "{\"command\":\"multicloud_flash_logout\"}"; }
    std::string plugin_label() const override { return "闪铸云插件 · FlashNetwork SDK 3.4.0"; }
};

} // namespace Slic3r::Cloud
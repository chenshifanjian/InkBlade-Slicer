// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "slic3r/Cloud/Core/CloudModule.hpp"

namespace Slic3r::Cloud {

class BambuCloudModule final : public IProviderModule {
public:
    std::string id() const override { return "bbl"; }
    std::string display_name() const override { return "拓竹云"; }
    int         order() const override { return 0; }
    bool        is_bambu_group() const override { return true; }
    std::vector<Device> list_devices(NetworkAgent&) const override { return {}; }
    std::string plugin_label() const override { return "Bambu Network Plugin"; }
};

} // namespace Slic3r::Cloud
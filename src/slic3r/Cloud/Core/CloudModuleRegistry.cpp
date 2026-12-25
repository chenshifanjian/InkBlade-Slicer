// SPDX-License-Identifier: AGPL-3.0-only

#include "CloudModuleRegistry.hpp"
#include "slic3r/Cloud/Providers/Bambu/BambuCloudModule.hpp"
#include "slic3r/Cloud/Providers/Flashforge/FlashforgeCloudModule.hpp"
#include "slic3r/Cloud/Providers/Snapmaker/SnapmakerCloudModule.hpp"

namespace Slic3r::Cloud {

const std::vector<std::shared_ptr<IProviderModule>>& modules()
{
    static const std::vector<std::shared_ptr<IProviderModule>> all = {
        std::make_shared<BambuCloudModule>(),
        std::make_shared<SnapmakerCloudModule>(),
        std::make_shared<FlashforgeCloudModule>(),
    };
    return all;
}

std::shared_ptr<IProviderModule> find(const std::string& id)
{
    for (const auto& m : modules())
        if (m->id() == id)
            return m;
    return nullptr;
}

} // namespace Slic3r::Cloud
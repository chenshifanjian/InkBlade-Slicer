// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include "CloudModule.hpp"
#include <memory>
#include <vector>

namespace Slic3r::Cloud {

// Static provider registry. Adding a provider means adding a module here and a
// CMake source entry; no GUI branch should grow for each vendor.
const std::vector<std::shared_ptr<IProviderModule>>& modules();
std::shared_ptr<IProviderModule> find(const std::string& id);

} // namespace Slic3r::Cloud
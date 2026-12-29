// SPDX-License-Identifier: AGPL-3.0-only
#pragma once

#include <memory>
#include <string>
#include <vector>

namespace Slic3r {
class NetworkAgent;
}

namespace Slic3r::Cloud {

struct Device {
    std::string id;
    std::string name;
    std::string model;
    bool        online{false};
    std::string task_status;
};

// A provider module owns everything vendor-specific: device discovery, display
// strings, open URL and login/logout command. The GUI only consumes this interface.
class IProviderModule {
public:
    virtual ~IProviderModule() = default;

    virtual std::string id() const = 0;
    virtual std::string display_name() const = 0;
    virtual int         order() const = 0;

    // Bambu devices are MachineObjects owned by DeviceManager, not cloud JSON.
    // The module only claims the group slot; the generic list stays in the GUI.
    virtual bool is_bambu_group() const { return false; }

    virtual std::vector<Device> list_devices(NetworkAgent& agent) const = 0;

    // Empty means "no embedded web page; use the provider dialog".
    virtual std::string open_url(const Device&) const { return {}; }
    virtual std::string login_command() const { return {}; }
    virtual std::string logout_command() const { return {}; }
    virtual std::string plugin_label() const { return {}; }
};

} // namespace Slic3r::Cloud
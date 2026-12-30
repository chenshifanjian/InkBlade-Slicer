// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#ifdef __linux__
#include <glib.h>
#include <glib/gstdio.h>
#include <cerrno>
#include <filesystem>
#include <string>
#include <sys/stat.h>
#include <unistd.h>

namespace Slic3r::GUI::Maker {
// Only WebKit reads or writes site data. The small active file below contains
// a random directory name, never an account identifier, cookie or login ticket.
inline bool privateDirectory(const std::string& path)
{
    if (g_mkdir(path.c_str(), 0700) != 0 && errno != EEXIST) return false;
    struct stat st{};
    return lstat(path.c_str(), &st) == 0 && S_ISDIR(st.st_mode) &&
           st.st_uid == geteuid() && (st.st_mode & 077) == 0;
}

inline std::string profileSlot(const std::string& dataDir, const std::string& account, bool cn)
{
    if (account.empty() || dataDir.empty() || !g_path_is_absolute(dataDir.c_str())) return {};
    const auto root = dataDir + "/MakerWorldProfiles";
    if (!privateDirectory(root)) return {};
    const auto key = (cn ? "cn:" : "global:") + account;
    auto* digest = g_compute_checksum_for_data(G_CHECKSUM_SHA256,
                        reinterpret_cast<const guchar*>(key.data()), key.size());
    if (!digest) return {};
    const auto slot = root + "/" + digest;
    g_free(digest);
    return privateDirectory(slot) ? slot : std::string();
}

inline std::string activeProfile(const std::string& slot)
{
    const auto path = slot + "/active";
    struct stat st{};
    if (lstat(path.c_str(), &st) != 0 || !S_ISREG(st.st_mode) || st.st_size != 36 ||
        st.st_uid != geteuid() || (st.st_mode & 077) != 0) return {};
    gchar* name = nullptr;
    gsize size = 0;
    if (!g_file_get_contents(path.c_str(), &name, &size, nullptr)) return {};
    std::string result;
    if (size == 36 && g_uuid_string_is_valid(name)) result = slot + "/" + name;
    g_free(name);
    return result;
}

inline std::string profilePath(const std::string& dataDir, const std::string& account, bool cn)
{
    const auto slot = profileSlot(dataDir, account, cn);
    if (slot.empty()) return {};
    auto path = activeProfile(slot);
    if (path.empty()) {
        gchar* name = g_uuid_string_random();
        path = slot + "/" + name;
        const bool created = g_mkdir(path.c_str(), 0700) == 0 &&
            g_file_set_contents_full((slot + "/active").c_str(), name, -1,
                G_FILE_SET_CONTENTS_CONSISTENT, 0600, nullptr);
        g_free(name);
        if (!created) return {};
    }
    if (!privateDirectory(path) || !privateDirectory(path + "/data") || !privateDirectory(path + "/cache")) return {};
    return path;
}

inline bool forgetProfile(const std::string& dataDir, const std::string& account, bool cn)
{
    const auto slot = profileSlot(dataDir, account, cn);
    if (slot.empty()) return false;
    const auto path = activeProfile(slot);
    // Detach first: asynchronous WebKit shutdown can still write to its old path.
    if (g_unlink((slot + "/active").c_str()) != 0 && errno != ENOENT) return false;
    if (!path.empty()) {
        std::error_code ec;
        std::filesystem::remove_all(path, ec);
        return !ec;
    }
    return true;
}
} // namespace Slic3r::GUI::Maker
#endif

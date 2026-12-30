// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace Slic3r::GUI::Maker {
inline bool same_owner(const std::string& expected, const std::string& current)
{
    return !expected.empty() && expected == current;
}

inline std::string origin(bool cn) { return cn ? "https://makerworld.com.cn" : "https://makerworld.com"; }
inline bool catalog(const std::string& base, const std::string& uri)
{
    const auto page = uri.substr(0, uri.find_first_of("?#"));
    const auto root = base + "/zh/studio/webview";
    return page == root || page == root + "/" || page == root + "/search" || page == root + "/search/";
}

inline bool download_url(std::string_view uri)
{
    // Signed paths and queries must survive byte-for-byte; inspect only the authority.
    if (uri.size() > 16384 || uri.substr(0, 8) != "https://") return false;
    for (unsigned char c : uri) if (c <= 32 || c == 127 || c == '\\') return false;
    const auto slash = uri.find_first_of("/?#", 8);
    if (slash == uri.npos || uri[slash] != '/' || slash + 1 == uri.size()) return false;
    const auto host = uri.substr(8, slash - 8);
    if (host.empty() || host.size()>253 || host.front()=='.' || host.find("..")!=host.npos ||
        host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-")!=host.npos) return false;
    if (uri.find("/api/sign-") != uri.npos) return false;
    for (std::string_view domain : {"makerworld.com.cn", "makerworld.com", "bblmw.cn", "bblmw.com", "bambulab.com", "bambulab.cn"}) {
        if (host == domain || (host.size() > domain.size() && host[host.size()-domain.size()-1] == '.' &&
            host.substr(host.size()-domain.size()) == domain)) return true;
    }
    return false;
}

// Single use; never carry a download intent to another document or another profile.
class Request {
    std::string page;
    std::int64_t until = 0;
public:
    void reset() { page.clear(); until = 0; }
    bool begin(const std::string& current, std::int64_t now) {
        if (current.empty() || (!page.empty() && current == page && now < until)) return false;
        page = current; until = now + 20000; return true;
    }
    bool take(const std::string& current, std::int64_t now) {
        const bool ok = !page.empty() && page == current && now < until;
        reset(); return ok;
    }
};

inline std::string component(const std::string& input)
{
    static constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (unsigned char c : input) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~') out += c;
        else { out += '%'; out += hex[c >> 4]; out += hex[c & 15]; }
    }
    return out;
}

// The ticket and the redirect have the same fixed regional origin. Never take either from JS.
inline std::string sign_in(bool cn, bool lab, const std::string& ticket)
{
    if (ticket.empty() || ticket.size() > 8192) return {};
    for (unsigned char c : ticket) if (c < 33 || c > 126) return {};
    const auto base = origin(cn);
    return base + "/api/sign-in/ticket?to=" + component(base + (lab ? "/zh/makerlab" : "/zh/studio/webview")) +
           "&ticket=" + component(ticket);
}
} // namespace Slic3r::GUI::Maker

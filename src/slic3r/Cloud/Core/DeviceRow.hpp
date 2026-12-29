// SPDX-License-Identifier: AGPL-3.0-only
#pragma once
#include <string>
#include <cctype>
namespace Slic3r::Cloud {
enum class Activity { Offline, Idle, Printing, Attention };
inline Activity activity(bool online, std::string state) {
    for (auto& ch : state) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    if (!online || state == "offline") return Activity::Offline;
    if (state == "paused" || state == "pause" || state == "error" || state == "failed" || state == "warning") return Activity::Attention;
    if (state == "printing" || state == "running" || state == "busy" || state == "print") return Activity::Printing;
    return Activity::Idle;
}
inline std::string subtitle(std::string model, const std::string& source) {
    for (std::string prefix : {"Bambu Lab ", "Snapmaker ", "Flashforge ", "FlashForge "})
        if (model.find(prefix) == 0) { model.erase(0, prefix.size()); break; }
    return model.empty() ? source : model + " · " + source;
}
enum class RowAction { Open, Edit, Logout };
inline RowAction rowAction(int x, int y, int width, int height) {
    int top = (height - 18) / 2;
    if (y >= top && y < top + 18) {
        if (x >= width - 24 && x < width - 6) return RowAction::Logout;
        if (x >= width - 48 && x < width - 30) return RowAction::Edit;
    }
    return RowAction::Open;
}
} // namespace Slic3r::Cloud

#include "slic3r/Cloud/Core/DeviceRow.hpp"
#include <cassert>
using namespace Slic3r::Cloud;
int main() {
    assert(subtitle("Bambu Lab P2S", "拓竹云") == "P2S · 拓竹云");
    assert(subtitle("Snapmaker U1", "快造云") == "U1 · 快造云");
    assert(subtitle("Flashforge AD5X", "闪铸云") == "AD5X · 闪铸云");
    assert(subtitle("", "局域网") == "局域网");
    assert(activity(false, "printing") == Activity::Offline);
    assert(activity(true, "PAUSED") == Activity::Attention);
    assert(activity(true, "running") == Activity::Printing);
    assert(activity(true, "ready") == Activity::Idle);
    assert(activity(true, "error") == Activity::Attention);
    assert(rowAction(151,22,190,44) == RowAction::Edit);
    assert(rowAction(174,22,190,44) == RowAction::Logout);
    assert(rowAction(174,3,190,44) == RowAction::Open);
    assert(rowAction(70,22,190,44) == RowAction::Open);
}

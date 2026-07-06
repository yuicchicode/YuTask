#pragma once

#include <string>
#include <vector>
#include <windows.h>

namespace yutask::platform::windows {

struct MonitorInfoLite {
    HMONITOR handle = nullptr;
    RECT workArea{};
    bool primary = false;
};

class MonitorManager {
public:
    std::vector<MonitorInfoLite> monitors() const;
    RECT resolveOverlayRect(const std::wstring& position, int monitorIndex, int manualX, int manualY, SIZE overlaySize) const;
};

} // namespace yutask::platform::windows

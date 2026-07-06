#include "platform/windows/MonitorManager.h"

#include <algorithm>

namespace yutask::platform::windows {
namespace {
BOOL CALLBACK enumProc(HMONITOR monitor, HDC, LPRECT, LPARAM data) {
    auto* out = reinterpret_cast<std::vector<MonitorInfoLite>*>(data);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    if (GetMonitorInfoW(monitor, &info)) {
        out->push_back({ monitor, info.rcWork, (info.dwFlags & MONITORINFOF_PRIMARY) != 0 });
    }
    return TRUE;
}
}

std::vector<MonitorInfoLite> MonitorManager::monitors() const {
    std::vector<MonitorInfoLite> result;
    EnumDisplayMonitors(nullptr, nullptr, enumProc, reinterpret_cast<LPARAM>(&result));
    if (result.empty()) {
        RECT fallback{};
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &fallback, 0);
        result.push_back({ nullptr, fallback, true });
    }
    std::stable_sort(result.begin(), result.end(), [](const MonitorInfoLite& a, const MonitorInfoLite& b) {
        return a.primary && !b.primary;
    });
    return result;
}

RECT MonitorManager::resolveOverlayRect(const std::wstring& position, int monitorIndex, int manualX, int manualY, SIZE overlaySize) const {
    const auto all = monitors();
    const auto index = (monitorIndex >= 0 && monitorIndex < static_cast<int>(all.size())) ? monitorIndex : 0;
    const RECT work = all[index].workArea;
    const int margin = 16;
    int x = work.left + margin;
    int y = work.top + margin;

    if (position == L"manual") {
        x = work.left + manualX;
        y = work.top + manualY;
    } else if (position == L"left_top") {
        x = work.left + margin; y = work.top + margin;
    } else if (position == L"left_middle") {
        x = work.left + margin; y = work.top + ((work.bottom - work.top) - overlaySize.cy) / 2;
    } else if (position == L"left_bottom") {
        x = work.left + margin; y = work.bottom - overlaySize.cy - margin;
    } else if (position == L"right_top") {
        x = work.right - overlaySize.cx - margin; y = work.top + margin;
    } else if (position == L"right_middle") {
        x = work.right - overlaySize.cx - margin; y = work.top + ((work.bottom - work.top) - overlaySize.cy) / 2;
    } else if (position == L"right_bottom") {
        x = work.right - overlaySize.cx - margin; y = work.bottom - overlaySize.cy - margin;
    } else if (position == L"top_middle") {
        x = work.left + ((work.right - work.left) - overlaySize.cx) / 2; y = work.top + margin;
    } else if (position == L"bottom_middle") {
        x = work.left + ((work.right - work.left) - overlaySize.cx) / 2; y = work.bottom - overlaySize.cy - margin;
    }

    return RECT{ x, y, x + overlaySize.cx, y + overlaySize.cy };
}

} // namespace yutask::platform::windows

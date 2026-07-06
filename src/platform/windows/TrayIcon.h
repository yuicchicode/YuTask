#pragma once

#include <string>
#include <windows.h>
#include <shellapi.h>

namespace yutask::platform::windows {

constexpr UINT WM_YUTASK_TRAY = WM_APP + 10;

enum TrayCommand : UINT {
    TrayOpenMain = 3001,
    TrayPauseAll,
    TrayToggleOverlay,
    TrayHistory,
    TraySettings,
    TrayExit
};

class TrayIcon {
public:
    bool create(HWND owner, HINSTANCE instance);
    void destroy();
    void showMenu(HWND owner);
    void notify(const std::wstring& title, const std::wstring& message);
    bool isCreated() const { return created_; }

private:
    NOTIFYICONDATAW nid_{};
    bool created_ = false;
};

} // namespace yutask::platform::windows

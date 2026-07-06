#include "platform/windows/TrayIcon.h"

namespace yutask::platform::windows {

bool TrayIcon::create(HWND owner, HINSTANCE instance) {
    nid_ = {};
    nid_.cbSize = sizeof(nid_);
    nid_.hWnd = owner;
    nid_.uID = 1;
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid_.uCallbackMessage = WM_YUTASK_TRAY;
    nid_.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(nid_.szTip, L"YuTask");
    created_ = Shell_NotifyIconW(NIM_ADD, &nid_) == TRUE;
    return created_;
}

void TrayIcon::destroy() {
    if (created_) {
        Shell_NotifyIconW(NIM_DELETE, &nid_);
        created_ = false;
    }
}

void TrayIcon::showMenu(HWND owner) {
    HMENU menu = CreatePopupMenu();
    AppendMenuW(menu, MF_STRING, TrayOpenMain, L"Open YuTask");
    AppendMenuW(menu, MF_STRING, TrayPauseAll, L"Pause all tasks");
    AppendMenuW(menu, MF_STRING, TrayToggleOverlay, L"Show/hide overlay");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, TrayHistory, L"History");
    AppendMenuW(menu, MF_STRING, TraySettings, L"Settings");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, TrayExit, L"Exit");

    POINT pt{};
    GetCursorPos(&pt);
    SetForegroundWindow(owner);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, owner, nullptr);
    DestroyMenu(menu);
}

void TrayIcon::notify(const std::wstring& title, const std::wstring& message) {
    if (!created_) return;
    nid_.uFlags = NIF_INFO;
    wcsncpy_s(nid_.szInfoTitle, title.c_str(), _TRUNCATE);
    wcsncpy_s(nid_.szInfo, message.c_str(), _TRUNCATE);
    nid_.dwInfoFlags = NIIF_INFO;
    Shell_NotifyIconW(NIM_MODIFY, &nid_);
    nid_.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
}

} // namespace yutask::platform::windows

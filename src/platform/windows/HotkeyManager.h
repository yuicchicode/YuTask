#pragma once

#include "storage/Storage.h"

#include <windows.h>

namespace yutask::platform::windows {

enum HotkeyId : int {
    HotkeyPlayPause = 101,
    HotkeyFinish = 102,
    HotkeyToggleOverlay = 103,
    HotkeyOpenMain = 104,
    HotkeyEmergency = 105
};

class HotkeyManager {
public:
    explicit HotkeyManager(HWND owner = nullptr) : owner_(owner) {}
    void setOwner(HWND owner) { owner_ = owner; }
    bool registerDefaults();
    bool registerFromSettings(const yutask::storage::Settings& settings);
    void unregisterAll();

private:
    bool registerOne(int id, const std::wstring& definition, const wchar_t* fallback);

    HWND owner_ = nullptr;
};

} // namespace yutask::platform::windows

#include "platform/windows/HotkeyManager.h"

#include <algorithm>
#include <cwctype>
#include <sstream>
#include <string>
#include <vector>

namespace yutask::platform::windows {
namespace {

std::wstring upper_no_spaces(std::wstring value) {
    value.erase(std::remove_if(value.begin(), value.end(), [](wchar_t c) { return std::iswspace(c) != 0; }), value.end());
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) { return static_cast<wchar_t>(std::towupper(c)); });
    return value;
}

std::vector<std::wstring> split_plus(const std::wstring& value) {
    std::vector<std::wstring> parts;
    std::wstring current;
    for (wchar_t c : value) {
        if (c == L'+') {
            if (!current.empty()) parts.push_back(current);
            current.clear();
        } else {
            current.push_back(c);
        }
    }
    if (!current.empty()) parts.push_back(current);
    return parts;
}

bool parse_hotkey(const std::wstring& text, UINT& modifiers, UINT& vk) {
    modifiers = 0;
    vk = 0;
    const auto parts = split_plus(upper_no_spaces(text));
    if (parts.empty()) return false;

    for (const auto& part : parts) {
        if (part == L"CTRL" || part == L"CONTROL") modifiers |= MOD_CONTROL;
        else if (part == L"ALT") modifiers |= MOD_ALT;
        else if (part == L"SHIFT") modifiers |= MOD_SHIFT;
        else if (part == L"WIN" || part == L"WINDOWS") modifiers |= MOD_WIN;
        else if (part.size() == 1) {
            const wchar_t c = part[0];
            if ((c >= L'A' && c <= L'Z') || (c >= L'0' && c <= L'9')) vk = static_cast<UINT>(c);
            else return false;
        } else if (part.size() >= 2 && part[0] == L'F') {
            int number = 0;
            try { number = std::stoi(part.substr(1)); }
            catch (...) { return false; }
            if (number >= 1 && number <= 24) vk = VK_F1 + static_cast<UINT>(number - 1);
            else return false;
        } else if (part == L"SPACE") vk = VK_SPACE;
        else if (part == L"ESC" || part == L"ESCAPE") vk = VK_ESCAPE;
        else if (part == L"TAB") vk = VK_TAB;
        else if (part == L"ENTER") vk = VK_RETURN;
        else return false;
    }

    return vk != 0;
}

} // namespace

bool HotkeyManager::registerDefaults() {
    yutask::storage::Settings defaults;
    return registerFromSettings(defaults);
}

bool HotkeyManager::registerFromSettings(const yutask::storage::Settings& settings) {
    if (!owner_) return false;
    unregisterAll();

    bool ok = true;
    ok = registerOne(HotkeyPlayPause, settings.hotkeyPlayPause, L"Ctrl+Alt+P") && ok;
    ok = registerOne(HotkeyFinish, settings.hotkeyFinish, L"Ctrl+Alt+F") && ok;
    ok = registerOne(HotkeyToggleOverlay, settings.hotkeyToggleOverlay, L"Ctrl+Alt+H") && ok;
    ok = registerOne(HotkeyOpenMain, settings.hotkeyOpenMain, L"Ctrl+Alt+O") && ok;
    ok = registerOne(HotkeyEmergency, settings.hotkeyEmergency, L"Ctrl+Alt+E") && ok;
    return ok;
}

bool HotkeyManager::registerOne(int id, const std::wstring& definition, const wchar_t* fallback) {
    UINT modifiers = 0;
    UINT vk = 0;
    if (!parse_hotkey(definition, modifiers, vk)) {
        parse_hotkey(fallback, modifiers, vk);
    }
    return RegisterHotKey(owner_, id, modifiers, vk) != FALSE;
}

void HotkeyManager::unregisterAll() {
    if (!owner_) return;
    UnregisterHotKey(owner_, HotkeyPlayPause);
    UnregisterHotKey(owner_, HotkeyFinish);
    UnregisterHotKey(owner_, HotkeyToggleOverlay);
    UnregisterHotKey(owner_, HotkeyOpenMain);
    UnregisterHotKey(owner_, HotkeyEmergency);
}

} // namespace yutask::platform::windows

#pragma once

#include <filesystem>
#include <string>

namespace yutask::storage {

struct Settings {
    bool showOverlay = true;
    bool alwaysOnTop = true;
    bool clickThrough = true;
    bool hoverBoost = true;
    double backgroundOpacity = 0.10;
    double textOpacity = 0.90;
    bool blurEnabled = true;
    int blurStrength = 75;
    std::wstring visualMode = L"acrylic"; // solid, blur, acrylic
    std::wstring backgroundColor = L"#0E0E12";
    std::wstring textColor = L"#F4F4FA";
    std::wstring accentColor = L"#7C5CFF";
    std::wstring borderColor = L"#FFFFFF";
    bool visualAlert = true;
    bool soundEnabled = false;
    int blinkCount = 5;
    int historyDays = 7;
    std::wstring overlayPosition = L"right_top";
    int monitorIndex = 0;
    int manualX = 80;
    int manualY = 80;
    bool restoreState = true;
    bool minimizeToTray = true;
    bool allowFullscreenOverlay = false;
    std::wstring language = L"en";
    std::wstring theme = L"dark";
    std::wstring hotkeyPlayPause = L"Ctrl+Alt+P";
    std::wstring hotkeyFinish = L"Ctrl+Alt+F";
    std::wstring hotkeyToggleOverlay = L"Ctrl+Alt+H";
    std::wstring hotkeyOpenMain = L"Ctrl+Alt+O";
    std::wstring hotkeyEmergency = L"Ctrl+Alt+E";
};

class Storage {
public:
    explicit Storage(std::filesystem::path baseDir);

    bool ensureDataFiles();
    std::filesystem::path settingsPath() const;
    std::filesystem::path tasksPath() const;
    std::filesystem::path historyPath() const;
    const std::filesystem::path& baseDir() const { return baseDir_; }

    static std::filesystem::path executableDirectory();
    static bool backupCorruptedFile(const std::filesystem::path& path);

private:
    std::filesystem::path baseDir_;
};

std::string wide_to_utf8(const std::wstring& value);
std::wstring utf8_to_wide(const std::string& value);

} // namespace yutask::storage

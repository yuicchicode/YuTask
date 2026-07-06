#include "storage/Storage.h"

#include <fstream>
#include <locale>
#include <codecvt>
#include <windows.h>

namespace yutask::storage {

Storage::Storage(std::filesystem::path baseDir) : baseDir_(std::move(baseDir)) {}

bool Storage::ensureDataFiles() {
    std::error_code ec;
    std::filesystem::create_directories(baseDir_, ec);
    if (ec) return false;

    const auto writeIfMissing = [](const std::filesystem::path& path, const char* content) {
        if (std::filesystem::exists(path)) return true;
        std::ofstream out(path, std::ios::binary);
        if (!out) return false;
        out << content;
        return true;
    };

    return writeIfMissing(settingsPath(), "{\n  \"show_overlay\": true,\n  \"history_days\": 7,\n  \"language\": \"en\",\n  \"visual_mode\": \"acrylic\",\n  \"background_opacity\": 0.10,\n  \"text_opacity\": 0.90,\n  \"blur_strength\": 75,\n  \"background_color\": \"#0E0E12\",\n  \"text_color\": \"#F4F4FA\",\n  \"accent_color\": \"#7C5CFF\",\n  \"border_color\": \"#FFFFFF\"\n}\n")
        && writeIfMissing(tasksPath(), "{\n  \"tasks\": []\n}\n")
        && writeIfMissing(historyPath(), "{\n  \"records\": []\n}\n");
}

std::filesystem::path Storage::settingsPath() const { return baseDir_ / L"settings.json"; }
std::filesystem::path Storage::tasksPath() const { return baseDir_ / L"tasks.json"; }
std::filesystem::path Storage::historyPath() const { return baseDir_ / L"history.json"; }

std::filesystem::path Storage::executableDirectory() {
    wchar_t buffer[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buffer, MAX_PATH);
    return std::filesystem::path(buffer).parent_path();
}

bool Storage::backupCorruptedFile(const std::filesystem::path& path) {
    if (!std::filesystem::exists(path)) return false;
    const auto backup = path.wstring() + L".corrupt." + std::to_wstring(GetTickCount64()) + L".bak";
    std::error_code ec;
    std::filesystem::copy_file(path, backup, std::filesystem::copy_options::overwrite_existing, ec);
    return !ec;
}

std::string wide_to_utf8(const std::wstring& value) {
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
    return converter.to_bytes(value);
}

std::wstring utf8_to_wide(const std::string& value) {
    std::wstring_convert<std::codecvt_utf8_utf16<wchar_t>> converter;
    return converter.from_bytes(value);
}

} // namespace yutask::storage

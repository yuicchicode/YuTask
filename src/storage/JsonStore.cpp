#include "storage/JsonStore.h"

#include <fstream>
#include <sstream>
#include <string>

namespace yutask::storage {
namespace {

std::string read_all(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) return {};
    std::ostringstream ss;
    ss << in.rdbuf();
    return ss.str();
}

bool write_all(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << text;
    return true;
}

std::string escape_json(const std::wstring& wide) {
    const auto value = wide_to_utf8(wide);
    std::string out;
    out.reserve(value.size() + 8);
    for (const char c : value) {
        switch (c) {
        case '\\': out += "\\\\"; break;
        case '"': out += "\\\""; break;
        case '\n': out += "\\n"; break;
        case '\r': break;
        case '\t': out += "\\t"; break;
        default: out += c; break;
        }
    }
    return out;
}

std::wstring unescape_json_to_wide(const std::string& value) {
    std::string out;
    out.reserve(value.size());
    for (std::size_t i = 0; i < value.size(); ++i) {
        if (value[i] == '\\' && i + 1 < value.size()) {
            const auto n = value[++i];
            if (n == 'n') out += '\n';
            else if (n == 't') out += '\t';
            else out += n;
        } else {
            out += value[i];
        }
    }
    return utf8_to_wide(out);
}

std::size_t key_pos(const std::string& text, const std::string& key) {
    return text.find("\"" + key + "\"");
}

bool bool_value(const std::string& text, const std::string& key, bool fallback) {
    const auto pos = key_pos(text, key);
    if (pos == std::string::npos) return fallback;
    const auto colon = text.find(':', pos);
    if (colon == std::string::npos) return fallback;
    const auto t = text.find("true", colon);
    const auto f = text.find("false", colon);
    if (t != std::string::npos && (f == std::string::npos || t < f)) return true;
    if (f != std::string::npos) return false;
    return fallback;
}

std::int64_t int_value(const std::string& text, const std::string& key, std::int64_t fallback) {
    const auto pos = key_pos(text, key);
    if (pos == std::string::npos) return fallback;
    const auto colon = text.find(':', pos);
    if (colon == std::string::npos) return fallback;
    auto start = text.find_first_of("-0123456789", colon + 1);
    if (start == std::string::npos) return fallback;
    auto end = text.find_first_not_of("-0123456789", start);
    try { return std::stoll(text.substr(start, end - start)); }
    catch (...) { return fallback; }
}

double double_value(const std::string& text, const std::string& key, double fallback) {
    const auto pos = key_pos(text, key);
    if (pos == std::string::npos) return fallback;
    const auto colon = text.find(':', pos);
    if (colon == std::string::npos) return fallback;
    auto start = text.find_first_of("-0123456789.", colon + 1);
    if (start == std::string::npos) return fallback;
    auto end = text.find_first_not_of("-0123456789.", start);
    try { return std::stod(text.substr(start, end - start)); }
    catch (...) { return fallback; }
}

std::wstring string_value(const std::string& text, const std::string& key, const std::wstring& fallback) {
    const auto pos = key_pos(text, key);
    if (pos == std::string::npos) return fallback;
    const auto colon = text.find(':', pos);
    if (colon == std::string::npos) return fallback;
    const auto firstQuote = text.find('"', colon + 1);
    if (firstQuote == std::string::npos) return fallback;
    std::string value;
    bool escaping = false;
    for (std::size_t i = firstQuote + 1; i < text.size(); ++i) {
        const char c = text[i];
        if (escaping) {
            value += '\\';
            value += c;
            escaping = false;
            continue;
        }
        if (c == '\\') {
            escaping = true;
            continue;
        }
        if (c == '"') return unescape_json_to_wide(value);
        value += c;
    }
    return fallback;
}

std::vector<std::string> object_chunks(const std::string& text) {
    std::vector<std::string> chunks;
    int depth = 0;
    std::size_t start = std::string::npos;
    bool inString = false;
    bool escape = false;
    for (std::size_t i = 0; i < text.size(); ++i) {
        const char c = text[i];
        if (escape) { escape = false; continue; }
        if (c == '\\') { escape = true; continue; }
        if (c == '"') { inString = !inString; continue; }
        if (inString) continue;
        if (c == '{') {
            // The files are shaped as { "tasks": [ { ... } ] } or { "records": [ { ... } ] }.
            // We return only the item objects, not the root object.
            if (depth == 1) start = i;
            ++depth;
        } else if (c == '}') {
            --depth;
            if (depth == 1 && start != std::string::npos) {
                chunks.push_back(text.substr(start, i - start + 1));
                start = std::string::npos;
            }
        }
    }
    return chunks;
}

} // namespace

bool JsonStore::loadSettings(Settings& settings) {
    const auto text = read_all(storage_.settingsPath());
    if (text.empty()) return false;
    settings.showOverlay = bool_value(text, "show_overlay", settings.showOverlay);
    settings.alwaysOnTop = bool_value(text, "always_on_top", settings.alwaysOnTop);
    settings.clickThrough = bool_value(text, "click_through", settings.clickThrough);
    settings.hoverBoost = bool_value(text, "hover_boost", settings.hoverBoost);
    settings.backgroundOpacity = double_value(text, "background_opacity", settings.backgroundOpacity);
    settings.textOpacity = double_value(text, "text_opacity", settings.textOpacity);
    settings.blurEnabled = bool_value(text, "blur_enabled", settings.blurEnabled);
    settings.blurStrength = static_cast<int>(int_value(text, "blur_strength", settings.blurStrength));
    if (settings.blurStrength <= 0) settings.blurEnabled = false;
    if (settings.blurEnabled && settings.blurStrength <= 0) settings.blurStrength = 75;
    settings.visualMode = string_value(text, "visual_mode", settings.visualMode);
    settings.backgroundColor = string_value(text, "background_color", settings.backgroundColor);
    settings.textColor = string_value(text, "text_color", settings.textColor);
    settings.accentColor = string_value(text, "accent_color", settings.accentColor);
    settings.borderColor = string_value(text, "border_color", settings.borderColor);
    settings.visualAlert = bool_value(text, "visual_alert", settings.visualAlert);
    settings.soundEnabled = bool_value(text, "sound_enabled", settings.soundEnabled);
    settings.blinkCount = static_cast<int>(int_value(text, "blink_count", settings.blinkCount));
    settings.historyDays = static_cast<int>(int_value(text, "history_days", settings.historyDays));
    settings.overlayPosition = string_value(text, "overlay_position", settings.overlayPosition);
    settings.monitorIndex = static_cast<int>(int_value(text, "monitor_index", settings.monitorIndex));
    settings.manualX = static_cast<int>(int_value(text, "manual_x", settings.manualX));
    settings.manualY = static_cast<int>(int_value(text, "manual_y", settings.manualY));
    settings.restoreState = bool_value(text, "restore_state", settings.restoreState);
    settings.minimizeToTray = bool_value(text, "minimize_to_tray", settings.minimizeToTray);
    settings.allowFullscreenOverlay = bool_value(text, "allow_fullscreen_overlay", settings.allowFullscreenOverlay);
    settings.language = string_value(text, "language", settings.language);
    settings.theme = string_value(text, "theme", settings.theme);
    settings.hotkeyPlayPause = string_value(text, "hotkey_play_pause", settings.hotkeyPlayPause);
    settings.hotkeyFinish = string_value(text, "hotkey_finish", settings.hotkeyFinish);
    settings.hotkeyToggleOverlay = string_value(text, "hotkey_toggle_overlay", settings.hotkeyToggleOverlay);
    settings.hotkeyOpenMain = string_value(text, "hotkey_open_main", settings.hotkeyOpenMain);
    settings.hotkeyEmergency = string_value(text, "hotkey_emergency", settings.hotkeyEmergency);
    return true;
}

bool JsonStore::saveSettings(const Settings& s) {
    std::ostringstream out;
    out << "{\n"
        << "  \"show_overlay\": " << (s.showOverlay ? "true" : "false") << ",\n"
        << "  \"always_on_top\": " << (s.alwaysOnTop ? "true" : "false") << ",\n"
        << "  \"click_through\": " << (s.clickThrough ? "true" : "false") << ",\n"
        << "  \"hover_boost\": " << (s.hoverBoost ? "true" : "false") << ",\n"
        << "  \"background_opacity\": " << s.backgroundOpacity << ",\n"
        << "  \"text_opacity\": " << s.textOpacity << ",\n"
        << "  \"blur_enabled\": " << (s.blurEnabled ? "true" : "false") << ",\n"
        << "  \"blur_strength\": " << s.blurStrength << ",\n"
        << "  \"visual_mode\": \"" << escape_json(s.visualMode) << "\",\n"
        << "  \"background_color\": \"" << escape_json(s.backgroundColor) << "\",\n"
        << "  \"text_color\": \"" << escape_json(s.textColor) << "\",\n"
        << "  \"accent_color\": \"" << escape_json(s.accentColor) << "\",\n"
        << "  \"border_color\": \"" << escape_json(s.borderColor) << "\",\n"
        << "  \"visual_alert\": " << (s.visualAlert ? "true" : "false") << ",\n"
        << "  \"sound_enabled\": " << (s.soundEnabled ? "true" : "false") << ",\n"
        << "  \"blink_count\": " << s.blinkCount << ",\n"
        << "  \"history_days\": " << s.historyDays << ",\n"
        << "  \"overlay_position\": \"" << escape_json(s.overlayPosition) << "\",\n"
        << "  \"monitor_index\": " << s.monitorIndex << ",\n"
        << "  \"manual_x\": " << s.manualX << ",\n"
        << "  \"manual_y\": " << s.manualY << ",\n"
        << "  \"restore_state\": " << (s.restoreState ? "true" : "false") << ",\n"
        << "  \"minimize_to_tray\": " << (s.minimizeToTray ? "true" : "false") << ",\n"
        << "  \"allow_fullscreen_overlay\": " << (s.allowFullscreenOverlay ? "true" : "false") << ",\n"
        << "  \"language\": \"" << escape_json(s.language) << "\",\n"
        << "  \"theme\": \"" << escape_json(s.theme) << "\",\n"
        << "  \"hotkey_play_pause\": \"" << escape_json(s.hotkeyPlayPause) << "\",\n"
        << "  \"hotkey_finish\": \"" << escape_json(s.hotkeyFinish) << "\",\n"
        << "  \"hotkey_toggle_overlay\": \"" << escape_json(s.hotkeyToggleOverlay) << "\",\n"
        << "  \"hotkey_open_main\": \"" << escape_json(s.hotkeyOpenMain) << "\",\n"
        << "  \"hotkey_emergency\": \"" << escape_json(s.hotkeyEmergency) << "\"\n"
        << "}\n";
    return write_all(storage_.settingsPath(), out.str());
}

bool JsonStore::loadTasks(std::vector<core::Task>& tasks) {
    const auto text = read_all(storage_.tasksPath());
    if (text.empty()) return false;
    tasks.clear();
    for (const auto& chunk : object_chunks(text)) {
        if (chunk.find("\"id\"") == std::string::npos) continue;
        core::Task task;
        task.id = static_cast<std::uint64_t>(int_value(chunk, "id", 0));
        task.name = string_value(chunk, "name", L"");
        task.description = string_value(chunk, "description", L"");
        task.mode = core::mode_from_wstring(string_value(chunk, "mode", L"stopwatch"));
        task.limitSeconds = int_value(chunk, "limit_seconds", 0);
        task.elapsedSeconds = int_value(chunk, "elapsed_seconds", 0);
        task.status = core::status_from_wstring(string_value(chunk, "status", L"pending"));
        task.createdAt = int_value(chunk, "created_at", 0);
        task.startedAt = int_value(chunk, "started_at", 0);
        task.pausedAt = int_value(chunk, "paused_at", 0);
        task.finishedAt = int_value(chunk, "finished_at", 0);
        task.autoStart = bool_value(chunk, "auto_start", false);
        task.autoStartEpoch = int_value(chunk, "auto_start_epoch", 0);
        task.recurring = bool_value(chunk, "recurring", false);
        task.recurrenceRule = string_value(chunk, "recurrence_rule", L"");
        task.pinned = bool_value(chunk, "pinned", false);
        task.exceededNotified = bool_value(chunk, "exceeded_notified", false);
        task.startedAutomatically = bool_value(chunk, "started_automatically", false);
        tasks.push_back(task);
    }
    return true;
}

bool JsonStore::saveTasks(const std::vector<core::Task>& tasks) {
    std::ostringstream out;
    out << "{\n  \"tasks\": [\n";
    for (std::size_t i = 0; i < tasks.size(); ++i) {
        const auto& t = tasks[i];
        out << "    {\n"
            << "      \"id\": " << t.id << ",\n"
            << "      \"name\": \"" << escape_json(t.name) << "\",\n"
            << "      \"description\": \"" << escape_json(t.description) << "\",\n"
            << "      \"mode\": \"" << escape_json(core::to_wstring(t.mode)) << "\",\n"
            << "      \"limit_seconds\": " << t.limitSeconds << ",\n"
            << "      \"elapsed_seconds\": " << t.elapsedSeconds << ",\n"
            << "      \"status\": \"" << escape_json(core::to_wstring(t.status)) << "\",\n"
            << "      \"created_at\": " << t.createdAt << ",\n"
            << "      \"started_at\": " << t.startedAt << ",\n"
            << "      \"paused_at\": " << t.pausedAt << ",\n"
            << "      \"finished_at\": " << t.finishedAt << ",\n"
            << "      \"auto_start\": " << (t.autoStart ? "true" : "false") << ",\n"
            << "      \"auto_start_epoch\": " << t.autoStartEpoch << ",\n"
            << "      \"recurring\": " << (t.recurring ? "true" : "false") << ",\n"
            << "      \"recurrence_rule\": \"" << escape_json(t.recurrenceRule) << "\",\n"
            << "      \"pinned\": " << (t.pinned ? "true" : "false") << ",\n"
            << "      \"exceeded_notified\": " << (t.exceededNotified ? "true" : "false") << ",\n"
            << "      \"started_automatically\": " << (t.startedAutomatically ? "true" : "false") << "\n"
            << "    }" << (i + 1 < tasks.size() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";
    return write_all(storage_.tasksPath(), out.str());
}

bool JsonStore::loadHistory(std::vector<core::HistoryRecord>& records) {
    const auto text = read_all(storage_.historyPath());
    if (text.empty()) return false;
    records.clear();
    for (const auto& chunk : object_chunks(text)) {
        if (chunk.find("\"task_id\"") == std::string::npos) continue;
        core::HistoryRecord r;
        r.taskId = static_cast<std::uint64_t>(int_value(chunk, "task_id", 0));
        r.taskName = string_value(chunk, "task_name", L"");
        r.startedAt = int_value(chunk, "started_at", 0);
        r.finishedAt = int_value(chunk, "finished_at", 0);
        r.plannedSeconds = int_value(chunk, "planned_seconds", 0);
        r.realSeconds = int_value(chunk, "real_seconds", 0);
        r.exceededSeconds = int_value(chunk, "exceeded_seconds", 0);
        r.pauseCount = static_cast<int>(int_value(chunk, "pause_count", 0));
        r.finalStatus = core::status_from_wstring(string_value(chunk, "final_status", L"finished"));
        r.startedAutomatically = bool_value(chunk, "started_automatically", false);
        records.push_back(r);
    }
    return true;
}

bool JsonStore::saveHistory(const std::vector<core::HistoryRecord>& records) {
    std::ostringstream out;
    out << "{\n  \"records\": [\n";
    for (std::size_t i = 0; i < records.size(); ++i) {
        const auto& r = records[i];
        out << "    {\n"
            << "      \"task_id\": " << r.taskId << ",\n"
            << "      \"task_name\": \"" << escape_json(r.taskName) << "\",\n"
            << "      \"started_at\": " << r.startedAt << ",\n"
            << "      \"finished_at\": " << r.finishedAt << ",\n"
            << "      \"planned_seconds\": " << r.plannedSeconds << ",\n"
            << "      \"real_seconds\": " << r.realSeconds << ",\n"
            << "      \"exceeded_seconds\": " << r.exceededSeconds << ",\n"
            << "      \"pause_count\": " << r.pauseCount << ",\n"
            << "      \"final_status\": \"" << escape_json(core::to_wstring(r.finalStatus)) << "\",\n"
            << "      \"started_automatically\": " << (r.startedAutomatically ? "true" : "false") << "\n"
            << "    }" << (i + 1 < records.size() ? "," : "") << "\n";
    }
    out << "  ]\n}\n";
    return write_all(storage_.historyPath(), out.str());
}

} // namespace yutask::storage

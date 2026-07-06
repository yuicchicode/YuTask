#include "core/Task.h"

#include <algorithm>
#include <cwctype>
#include <iomanip>
#include <sstream>

namespace yutask::core {

namespace {
std::wstring lower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t c) {
        return static_cast<wchar_t>(std::towlower(c));
    });
    return value;
}
}

std::wstring to_wstring(TaskMode mode) {
    return mode == TaskMode::Countdown ? L"countdown" : L"stopwatch";
}

std::wstring to_wstring(TaskStatus status) {
    switch (status) {
    case TaskStatus::Pending: return L"pending";
    case TaskStatus::Scheduled: return L"scheduled";
    case TaskStatus::Running: return L"running";
    case TaskStatus::Paused: return L"paused";
    case TaskStatus::Finished: return L"finished";
    case TaskStatus::Exceeded: return L"exceeded";
    case TaskStatus::Cancelled: return L"cancelled";
    default: return L"pending";
    }
}

TaskMode mode_from_wstring(const std::wstring& value) {
    return lower(value) == L"countdown" ? TaskMode::Countdown : TaskMode::Stopwatch;
}

TaskStatus status_from_wstring(const std::wstring& value) {
    const auto v = lower(value);
    if (v == L"scheduled") return TaskStatus::Scheduled;
    if (v == L"running") return TaskStatus::Running;
    if (v == L"paused") return TaskStatus::Paused;
    if (v == L"finished") return TaskStatus::Finished;
    if (v == L"exceeded") return TaskStatus::Exceeded;
    if (v == L"cancelled") return TaskStatus::Cancelled;
    return TaskStatus::Pending;
}

std::wstring format_duration(std::int64_t totalSeconds) {
    if (totalSeconds < 0) totalSeconds = -totalSeconds;
    const auto hours = totalSeconds / 3600;
    const auto minutes = (totalSeconds % 3600) / 60;
    const auto seconds = totalSeconds % 60;

    std::wstringstream ss;
    ss << std::setfill(L'0') << std::setw(2) << hours << L":"
       << std::setw(2) << minutes << L":"
       << std::setw(2) << seconds;
    return ss.str();
}

std::wstring format_task_for_overlay(const Task& task) {
    std::wstring text = task.name.empty() ? L"Task" : task.name;
    text += L" · ";

    if (task.limitSeconds > 0 && task.elapsedSeconds > task.limitSeconds) {
        text += L"+" + format_duration(task.elapsedSeconds - task.limitSeconds);
        return text;
    }

    if (task.mode == TaskMode::Countdown && task.limitSeconds > 0) {
        text += format_duration(task.limitSeconds - task.elapsedSeconds);
        return text;
    }

    text += format_duration(task.elapsedSeconds);
    return text;
}

std::int64_t now_epoch_seconds() {
    return std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::system_clock::now().time_since_epoch()).count();
}

} // namespace yutask::core

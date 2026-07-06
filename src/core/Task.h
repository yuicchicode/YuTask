#pragma once

#include <chrono>
#include <cstdint>
#include <string>
#include <vector>

namespace yutask::core {

enum class TaskMode {
    Stopwatch,
    Countdown
};

enum class TaskStatus {
    Pending,
    Scheduled,
    Running,
    Paused,
    Finished,
    Exceeded,
    Cancelled
};

struct TimePointPair {
    std::int64_t pauseEpoch = 0;
    std::int64_t resumeEpoch = 0;
};

struct Task {
    std::uint64_t id = 0;
    std::wstring name;
    std::wstring description;
    TaskMode mode = TaskMode::Stopwatch;
    std::int64_t limitSeconds = 0;
    std::int64_t elapsedSeconds = 0;
    TaskStatus status = TaskStatus::Pending;
    std::int64_t createdAt = 0;
    std::int64_t startedAt = 0;
    std::int64_t pausedAt = 0;
    std::int64_t finishedAt = 0;
    std::vector<TimePointPair> pauses;
    bool autoStart = false;
    std::int64_t autoStartEpoch = 0;
    bool recurring = false;
    std::wstring recurrenceRule;
    bool pinned = false;
    bool exceededNotified = false;
    bool startedAutomatically = false;

    // Runtime-only field. It is intentionally not persisted.
    std::chrono::steady_clock::time_point lastTick = std::chrono::steady_clock::now();
};

std::wstring to_wstring(TaskMode mode);
std::wstring to_wstring(TaskStatus status);
TaskMode mode_from_wstring(const std::wstring& value);
TaskStatus status_from_wstring(const std::wstring& value);
std::wstring format_duration(std::int64_t totalSeconds);
std::wstring format_task_for_overlay(const Task& task);
std::int64_t now_epoch_seconds();

} // namespace yutask::core

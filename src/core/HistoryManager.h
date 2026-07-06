#pragma once

#include "core/Task.h"

#include <cstdint>
#include <string>
#include <vector>

namespace yutask::core {

struct HistoryRecord {
    std::uint64_t taskId = 0;
    std::wstring taskName;
    std::int64_t startedAt = 0;
    std::int64_t finishedAt = 0;
    std::int64_t plannedSeconds = 0;
    std::int64_t realSeconds = 0;
    std::int64_t exceededSeconds = 0;
    int pauseCount = 0;
    TaskStatus finalStatus = TaskStatus::Finished;
    bool startedAutomatically = false;
};

class HistoryManager {
public:
    void addFromTask(const Task& task);
    void pruneOlderThanDays(int days);
    void clear();

    std::vector<HistoryRecord>& records() { return records_; }
    const std::vector<HistoryRecord>& records() const { return records_; }
    void setRecords(std::vector<HistoryRecord> records) { records_ = std::move(records); }

private:
    std::vector<HistoryRecord> records_;
};

} // namespace yutask::core

#include "core/HistoryManager.h"

#include <algorithm>

namespace yutask::core {

void HistoryManager::addFromTask(const Task& task) {
    if (task.finishedAt == 0) return;

    HistoryRecord record;
    record.taskId = task.id;
    record.taskName = task.name;
    record.startedAt = task.startedAt;
    record.finishedAt = task.finishedAt;
    record.plannedSeconds = task.limitSeconds;
    record.realSeconds = task.elapsedSeconds;
    record.exceededSeconds = task.limitSeconds > 0 && task.elapsedSeconds > task.limitSeconds
        ? task.elapsedSeconds - task.limitSeconds
        : 0;
    record.pauseCount = static_cast<int>(task.pauses.size());
    record.finalStatus = task.status;
    record.startedAutomatically = task.startedAutomatically;
    records_.push_back(record);
}

void HistoryManager::pruneOlderThanDays(int days) {
    if (days <= 0) {
        records_.clear();
        return;
    }
    const auto cutoff = now_epoch_seconds() - static_cast<std::int64_t>(days) * 24 * 60 * 60;
    records_.erase(std::remove_if(records_.begin(), records_.end(), [cutoff](const HistoryRecord& record) {
        return record.finishedAt > 0 && record.finishedAt < cutoff;
    }), records_.end());
}

void HistoryManager::clear() {
    records_.clear();
}

} // namespace yutask::core

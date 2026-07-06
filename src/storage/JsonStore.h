#pragma once

#include "core/HistoryManager.h"
#include "core/Task.h"
#include "storage/Storage.h"

#include <vector>

namespace yutask::storage {

class JsonStore {
public:
    explicit JsonStore(Storage& storage) : storage_(storage) {}

    bool loadSettings(Settings& settings);
    bool saveSettings(const Settings& settings);

    bool loadTasks(std::vector<core::Task>& tasks);
    bool saveTasks(const std::vector<core::Task>& tasks);

    bool loadHistory(std::vector<core::HistoryRecord>& records);
    bool saveHistory(const std::vector<core::HistoryRecord>& records);

private:
    Storage& storage_;
};

} // namespace yutask::storage

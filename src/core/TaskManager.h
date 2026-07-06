#pragma once

#include "core/Task.h"

#include <functional>
#include <optional>
#include <vector>

namespace yutask::core {

class TaskManager {
public:
    using TaskCallback = std::function<void(const Task&)>;

    Task& createTask(std::wstring name,
                     TaskMode mode,
                     std::int64_t limitSeconds,
                     bool startNow,
                     bool scheduled,
                     std::int64_t autoStartEpoch);

    bool removeTask(std::uint64_t id);
    bool startTask(std::uint64_t id, bool automatic = false);
    bool pauseTask(std::uint64_t id);
    bool resumeTask(std::uint64_t id);
    bool finishTask(std::uint64_t id);
    bool cancelTask(std::uint64_t id);
    bool duplicateTask(std::uint64_t id);
    bool reopenTask(std::uint64_t id);
    bool pinTask(std::uint64_t id);

    void pauseAll();
    void restoreRunningAsPaused();
    void tick();

    Task* findTask(std::uint64_t id);
    const Task* findTask(std::uint64_t id) const;
    const Task* overlayTask() const;
    std::vector<Task>& tasks() { return tasks_; }
    const std::vector<Task>& tasks() const { return tasks_; }

    void setTasks(std::vector<Task> tasks);
    void setNextId(std::uint64_t value) { nextId_ = value; }
    std::uint64_t nextId() const { return nextId_; }

    void setOnExceeded(TaskCallback cb) { onExceeded_ = std::move(cb); }
    void setOnAutoStarted(TaskCallback cb) { onAutoStarted_ = std::move(cb); }
    void setOnChanged(std::function<void()> cb) { onChanged_ = std::move(cb); }

private:
    std::wstring generateTaskName() const;
    void notifyChanged();
    bool isTickingStatus(TaskStatus status) const;

    std::vector<Task> tasks_;
    std::uint64_t nextId_ = 1;
    std::uint64_t mostRecentlyStartedId_ = 0;
    TaskCallback onExceeded_;
    TaskCallback onAutoStarted_;
    std::function<void()> onChanged_;
};

} // namespace yutask::core

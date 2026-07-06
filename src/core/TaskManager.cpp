#include "core/TaskManager.h"

#include <algorithm>
#include <chrono>

namespace yutask::core {

Task& TaskManager::createTask(std::wstring name,
                              TaskMode mode,
                              std::int64_t limitSeconds,
                              bool startNow,
                              bool scheduled,
                              std::int64_t autoStartEpoch) {
    Task task;
    task.id = nextId_++;
    task.name = name.empty() ? generateTaskName() : std::move(name);
    task.mode = mode;
    task.limitSeconds = limitSeconds;
    task.createdAt = now_epoch_seconds();
    task.autoStart = scheduled;
    task.autoStartEpoch = scheduled ? autoStartEpoch : 0;
    task.status = scheduled ? TaskStatus::Scheduled : TaskStatus::Pending;
    tasks_.push_back(task);

    Task& created = tasks_.back();
    if (startNow) {
        startTask(created.id);
    } else {
        notifyChanged();
    }
    return created;
}

bool TaskManager::removeTask(std::uint64_t id) {
    const auto before = tasks_.size();
    tasks_.erase(std::remove_if(tasks_.begin(), tasks_.end(), [id](const Task& task) {
        return task.id == id;
    }), tasks_.end());
    if (tasks_.size() != before) {
        notifyChanged();
        return true;
    }
    return false;
}

bool TaskManager::startTask(std::uint64_t id, bool automatic) {
    auto* task = findTask(id);
    if (!task) return false;
    if (task->status == TaskStatus::Running || task->status == TaskStatus::Exceeded) return true;
    if (task->status == TaskStatus::Finished || task->status == TaskStatus::Cancelled) {
        task->elapsedSeconds = 0;
    }
    task->status = TaskStatus::Running;
    task->startedAt = task->startedAt == 0 ? now_epoch_seconds() : task->startedAt;
    task->pausedAt = 0;
    task->lastTick = std::chrono::steady_clock::now();
    task->startedAutomatically = automatic;
    mostRecentlyStartedId_ = task->id;
    notifyChanged();
    return true;
}

bool TaskManager::pauseTask(std::uint64_t id) {
    auto* task = findTask(id);
    if (!task || !isTickingStatus(task->status)) return false;
    tick();
    task->status = TaskStatus::Paused;
    task->pausedAt = now_epoch_seconds();
    task->pauses.push_back({ task->pausedAt, 0 });
    notifyChanged();
    return true;
}

bool TaskManager::resumeTask(std::uint64_t id) {
    auto* task = findTask(id);
    if (!task || task->status != TaskStatus::Paused) return false;
    task->status = (task->limitSeconds > 0 && task->elapsedSeconds > task->limitSeconds) ? TaskStatus::Exceeded : TaskStatus::Running;
    task->lastTick = std::chrono::steady_clock::now();
    if (!task->pauses.empty() && task->pauses.back().resumeEpoch == 0) {
        task->pauses.back().resumeEpoch = now_epoch_seconds();
    }
    mostRecentlyStartedId_ = task->id;
    notifyChanged();
    return true;
}

bool TaskManager::finishTask(std::uint64_t id) {
    auto* task = findTask(id);
    if (!task) return false;
    tick();
    task->status = TaskStatus::Finished;
    task->finishedAt = now_epoch_seconds();
    notifyChanged();
    return true;
}

bool TaskManager::cancelTask(std::uint64_t id) {
    auto* task = findTask(id);
    if (!task) return false;
    task->status = TaskStatus::Cancelled;
    task->finishedAt = now_epoch_seconds();
    notifyChanged();
    return true;
}

bool TaskManager::duplicateTask(std::uint64_t id) {
    const auto* original = findTask(id);
    if (!original) return false;
    Task copy = *original;
    copy.id = nextId_++;
    copy.name += L" copy";
    copy.elapsedSeconds = 0;
    copy.status = TaskStatus::Pending;
    copy.createdAt = now_epoch_seconds();
    copy.startedAt = copy.pausedAt = copy.finishedAt = 0;
    copy.pauses.clear();
    copy.pinned = false;
    copy.exceededNotified = false;
    tasks_.push_back(copy);
    notifyChanged();
    return true;
}

bool TaskManager::reopenTask(std::uint64_t id) {
    auto* task = findTask(id);
    if (!task || task->status != TaskStatus::Finished) return false;
    task->status = TaskStatus::Paused;
    task->finishedAt = 0;
    notifyChanged();
    return true;
}

bool TaskManager::pinTask(std::uint64_t id) {
    bool found = false;
    for (auto& task : tasks_) {
        task.pinned = task.id == id;
        found = found || task.pinned;
    }
    if (found) notifyChanged();
    return found;
}

void TaskManager::pauseAll() {
    tick();
    const auto epoch = now_epoch_seconds();
    for (auto& task : tasks_) {
        if (isTickingStatus(task.status)) {
            task.status = TaskStatus::Paused;
            task.pausedAt = epoch;
            task.pauses.push_back({ epoch, 0 });
        }
    }
    notifyChanged();
}

void TaskManager::restoreRunningAsPaused() {
    for (auto& task : tasks_) {
        if (isTickingStatus(task.status)) {
            task.status = TaskStatus::Paused;
            task.pausedAt = now_epoch_seconds();
        }
    }
    notifyChanged();
}

void TaskManager::tick() {
    bool changed = false;
    const auto nowSteady = std::chrono::steady_clock::now();
    const auto nowSystem = now_epoch_seconds();

    for (auto& task : tasks_) {
        if (task.status == TaskStatus::Scheduled && task.autoStart && task.autoStartEpoch > 0 && nowSystem >= task.autoStartEpoch) {
            task.status = TaskStatus::Running;
            task.startedAt = nowSystem;
            task.startedAutomatically = true;
            task.lastTick = nowSteady;
            mostRecentlyStartedId_ = task.id;
            task.autoStart = false;
            changed = true;
            if (onAutoStarted_) onAutoStarted_(task);
        }

        if (!isTickingStatus(task.status)) continue;

        const auto delta = std::chrono::duration_cast<std::chrono::seconds>(nowSteady - task.lastTick).count();
        if (delta <= 0) continue;
        task.elapsedSeconds += delta;
        task.lastTick += std::chrono::seconds(delta);
        changed = true;

        if (task.limitSeconds > 0 && task.elapsedSeconds > task.limitSeconds) {
            if (task.status != TaskStatus::Exceeded) {
                task.status = TaskStatus::Exceeded;
            }
            if (!task.exceededNotified) {
                task.exceededNotified = true;
                if (onExceeded_) onExceeded_(task);
            }
        }
    }

    if (changed) notifyChanged();
}

Task* TaskManager::findTask(std::uint64_t id) {
    auto it = std::find_if(tasks_.begin(), tasks_.end(), [id](const Task& task) { return task.id == id; });
    return it == tasks_.end() ? nullptr : &(*it);
}

const Task* TaskManager::findTask(std::uint64_t id) const {
    auto it = std::find_if(tasks_.begin(), tasks_.end(), [id](const Task& task) { return task.id == id; });
    return it == tasks_.end() ? nullptr : &(*it);
}

const Task* TaskManager::overlayTask() const {
    auto pinned = std::find_if(tasks_.begin(), tasks_.end(), [](const Task& task) {
        return task.pinned;
    });
    if (pinned != tasks_.end()) return &(*pinned);

    if (mostRecentlyStartedId_ != 0) {
        if (const auto* task = findTask(mostRecentlyStartedId_)) return task;
    }

    auto running = std::find_if(tasks_.rbegin(), tasks_.rend(), [this](const Task& task) {
        return isTickingStatus(task.status) || task.status == TaskStatus::Paused || task.status == TaskStatus::Scheduled;
    });
    return running == tasks_.rend() ? nullptr : &(*running);
}

void TaskManager::setTasks(std::vector<Task> tasks) {
    tasks_ = std::move(tasks);
    nextId_ = 1;
    mostRecentlyStartedId_ = 0;
    for (auto& task : tasks_) {
        nextId_ = std::max(nextId_, task.id + 1);
        task.lastTick = std::chrono::steady_clock::now();
        if (task.status == TaskStatus::Running || task.status == TaskStatus::Exceeded) {
            mostRecentlyStartedId_ = task.id;
        }
    }
    notifyChanged();
}

std::wstring TaskManager::generateTaskName() const {
    return L"Task " + std::to_wstring(tasks_.size() + 1);
}

void TaskManager::notifyChanged() {
    if (onChanged_) onChanged_();
}

bool TaskManager::isTickingStatus(TaskStatus status) const {
    return status == TaskStatus::Running || status == TaskStatus::Exceeded;
}

} // namespace yutask::core

#pragma once

#include "core/TaskManager.h"

namespace yutask::core {

class TimerEngine {
public:
    explicit TimerEngine(TaskManager& manager) : manager_(manager) {}
    void tick() { manager_.tick(); }

private:
    TaskManager& manager_;
};

} // namespace yutask::core

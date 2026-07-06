#pragma once

#include <windows.h>

namespace yutask::platform::windows {

class SingleInstance {
public:
    SingleInstance() = default;
    ~SingleInstance();

    bool acquire();
    bool alreadyRunning() const { return alreadyRunning_; }

private:
    HANDLE mutex_ = nullptr;
    bool alreadyRunning_ = false;
};

} // namespace yutask::platform::windows

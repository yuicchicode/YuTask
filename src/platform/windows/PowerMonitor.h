#pragma once

#include <windows.h>

namespace yutask::platform::windows {

class PowerMonitor {
public:
    enum class Event {
        None,
        Suspend,
        Resume
    };

    static Event translateMessage(WPARAM wparam);
};

} // namespace yutask::platform::windows

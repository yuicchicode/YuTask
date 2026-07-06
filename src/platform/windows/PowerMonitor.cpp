#include "platform/windows/PowerMonitor.h"

namespace yutask::platform::windows {

PowerMonitor::Event PowerMonitor::translateMessage(WPARAM wparam) {
    switch (wparam) {
    case PBT_APMSUSPEND:
        return Event::Suspend;
    case PBT_APMRESUMEAUTOMATIC:
    case PBT_APMRESUMESUSPEND:
        return Event::Resume;
    default:
        return Event::None;
    }
}

} // namespace yutask::platform::windows

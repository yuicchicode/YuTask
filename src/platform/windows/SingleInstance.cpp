#include "platform/windows/SingleInstance.h"

namespace yutask::platform::windows {

SingleInstance::~SingleInstance() {
    if (mutex_) {
        CloseHandle(mutex_);
        mutex_ = nullptr;
    }
}

bool SingleInstance::acquire() {
    // Use Local\ instead of Global\ so the app does not require elevated privileges
    // or SeCreateGlobalPrivilege on stricter Windows installations.
    mutex_ = CreateMutexW(nullptr, TRUE, L"Local\\YuTask.SingleInstance");
    if (!mutex_) {
        wchar_t message[256]{};
        wsprintfW(message, L"Could not create the single-instance mutex. Windows error: %lu", GetLastError());
        MessageBoxW(nullptr, message, L"YuTask - startup error", MB_OK | MB_ICONERROR);
        return false;
    }
    alreadyRunning_ = GetLastError() == ERROR_ALREADY_EXISTS;
    return !alreadyRunning_;
}

} // namespace yutask::platform::windows

#pragma once

#include "core/HistoryManager.h"
#include "core/TaskManager.h"
#include "core/TimerEngine.h"
#include "platform/windows/HotkeyManager.h"
#include "platform/windows/MainWindow.h"
#include "platform/windows/MonitorManager.h"
#include "platform/windows/OverlayWindow.h"
#include "platform/windows/SingleInstance.h"
#include "platform/windows/TrayIcon.h"
#include "storage/JsonStore.h"
#include "storage/Storage.h"

#include <memory>
#include <windows.h>

namespace yutask::app {

class App {
public:
    App();
    ~App();

    bool initialize(HINSTANCE instance, int showCmd);
    int run();
    void shutdown();

    core::TaskManager& taskManager() { return taskManager_; }
    const core::TaskManager& taskManager() const { return taskManager_; }
    core::HistoryManager& historyManager() { return historyManager_; }
    storage::Settings& settings() { return settings_; }

    void createTask(const std::wstring& name, core::TaskMode mode, std::int64_t seconds, bool startNow, bool scheduled, std::int64_t autoStartEpoch);
    void playPauseTask(std::uint64_t id);
    void finishTask(std::uint64_t id);
    void pinTask(std::uint64_t id);
    void duplicateTask(std::uint64_t id);
    void reopenTask(std::uint64_t id);
    void deleteTask(std::uint64_t id);
    void pauseAllTasks();
    void toggleOverlay();
    void openMainWindow();
    void applySettings();
    void saveAll();

private:
    static LRESULT CALLBACK HostWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
    LRESULT handleHostMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);

    bool createHostWindow();
    void loadData();
    void wireCallbacks();
    void updateOverlayText();
    void repositionOverlay();
    void notify(const std::wstring& title, const std::wstring& message, bool blink = false);
    bool confirmStartingAlongside(std::uint64_t taskId);
    void handleHotkey(int id);
    void handleTrayCommand(UINT id);

    HINSTANCE instance_ = nullptr;
    HWND hostHwnd_ = nullptr;
    bool running_ = false;

    storage::Storage storage_;
    storage::JsonStore jsonStore_;
    storage::Settings settings_;

    core::TaskManager taskManager_;
    core::HistoryManager historyManager_;
    core::TimerEngine timerEngine_;

    platform::windows::SingleInstance singleInstance_;
    platform::windows::TrayIcon trayIcon_;
    platform::windows::HotkeyManager hotkeys_;
    platform::windows::MonitorManager monitorManager_;
    platform::windows::OverlayWindow overlayWindow_;
    platform::windows::MainWindow mainWindow_;
};

} // namespace yutask::app

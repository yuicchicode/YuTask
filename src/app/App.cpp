#include "app/App.h"

#include "platform/windows/PowerMonitor.h"
#include "platform/windows/WindowMessages.h"

#include <algorithm>
#include <shellapi.h>
#include <sstream>
#include <iterator>

namespace yutask::app {
using namespace yutask::platform::windows;

namespace {

int clampPercent(WPARAM value) {
    const int pct = static_cast<int>(value);
    return std::max(0, std::min(100, pct));
}

const wchar_t* overlayPositionKeyFromIndex(int index) {
    switch (index) {
    case 0: return L"left_top";
    case 1: return L"left_middle";
    case 2: return L"left_bottom";
    case 3: return L"right_top";
    case 4: return L"right_middle";
    case 5: return L"right_bottom";
    case 6: return L"top_middle";
    case 7: return L"bottom_middle";
    case 8: return L"manual";
    default: return L"right_top";
    }
}

const wchar_t* visualModeKeyFromIndex(int index) {
    switch (index) {
    case 0: return L"solid";
    case 1: return L"blur";
    case 2: return L"acrylic";
    default: return L"acrylic";
    }
}

const wchar_t* languageKeyFromIndex(int index) {
    return index == 1 ? L"pt" : L"en";
}

std::wstring cyclePaletteColor(const std::wstring& current, int paletteId) {
    static const wchar_t* background[] = { L"#0E0E12", L"#050508", L"#15101F", L"#07171D", L"#1A1208", L"#F4F4F7" };
    static const wchar_t* text[] = { L"#F4F4FA", L"#EADFFF", L"#D7FFF1", L"#FFE8C7", L"#111116" };
    static const wchar_t* accent[] = { L"#7C5CFF", L"#00D1FF", L"#2EE59D", L"#FFB84D", L"#FF5C8A", L"#FFFFFF" };
    static const wchar_t* border[] = { L"#FFFFFF", L"#7C5CFF", L"#00D1FF", L"#2EE59D", L"#FFB84D", L"#404052" };

    const wchar_t** values = background;
    int count = static_cast<int>(std::size(background));
    if (paletteId == 1) { values = text; count = static_cast<int>(std::size(text)); }
    else if (paletteId == 2) { values = accent; count = static_cast<int>(std::size(accent)); }
    else if (paletteId == 3) { values = border; count = static_cast<int>(std::size(border)); }

    int index = -1;
    for (int i = 0; i < count; ++i) {
        if (current == values[i]) { index = i; break; }
    }
    return values[(index + 1) % count];
}

} // namespace

App::App()
    : storage_(storage::Storage::executableDirectory() / L"data"),
      jsonStore_(storage_),
      timerEngine_(taskManager_) {}

App::~App() {
    shutdown();
}

bool App::initialize(HINSTANCE instance, int showCmd) {
    instance_ = instance;

    if (!singleInstance_.acquire()) {
        MessageBoxW(nullptr, L"YuTask is already running.", L"YuTask", MB_OK | MB_ICONINFORMATION);
        return false;
    }

    if (!storage_.ensureDataFiles()) {
        MessageBoxW(nullptr, L"Could not create/load the YuTask local data folder.", L"YuTask - startup error", MB_OK | MB_ICONERROR);
        return false;
    }
    loadData();
    wireCallbacks();

    if (!createHostWindow()) {
        MessageBoxW(nullptr, L"Could not create the YuTask host window.", L"YuTask - startup error", MB_OK | MB_ICONERROR);
        return false;
    }

    if (!trayIcon_.create(hostHwnd_, instance_)) {
        MessageBoxW(nullptr, L"YuTask started, but could not create the system tray icon.", L"YuTask - warning", MB_OK | MB_ICONWARNING);
    }

    hotkeys_.setOwner(hostHwnd_);
    hotkeys_.registerFromSettings(settings_);

    if (!overlayWindow_.create(instance_, hostHwnd_)) {
        MessageBoxW(nullptr, L"YuTask started, but could not create the floating overlay.", L"YuTask - warning", MB_OK | MB_ICONWARNING);
    } else {
        overlayWindow_.applySettings(settings_);
        repositionOverlay();
        overlayWindow_.show(settings_.showOverlay);
    }

    if (!mainWindow_.create(instance_, this)) {
        MessageBoxW(nullptr, L"Could not create the YuTask fallback main window.", L"YuTask - startup error", MB_OK | MB_ICONERROR);
        return false;
    }
    // The overlay is the primary UI. The large window is now an optional advanced panel
    // opened from the tray, hotkey, or the overlay mini-panel.
    (void)showCmd;
    if (settings_.showOverlay) {
        overlayWindow_.show(true);
        repositionOverlay();
    }

    SetTimer(hostHwnd_, 1, 1000, nullptr);
    updateOverlayText();
    running_ = true;
    return true;
}

int App::run() {
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

void App::shutdown() {
    if (!running_ && !hostHwnd_) return;
    running_ = false;
    saveAll();
    hotkeys_.unregisterAll();
    trayIcon_.destroy();
    overlayWindow_.destroy();
    if (hostHwnd_) {
        DestroyWindow(hostHwnd_);
        hostHwnd_ = nullptr;
    }
}

void App::createTask(const std::wstring& name, core::TaskMode mode, std::int64_t seconds, bool startNow, bool scheduled, std::int64_t autoStartEpoch) {
    if (startNow && !confirmStartingAlongside(0)) return;
    taskManager_.createTask(name, mode, seconds, startNow, scheduled, autoStartEpoch);
    saveAll();
}

void App::playPauseTask(std::uint64_t id) {
    if (id == 0) return;
    auto* task = taskManager_.findTask(id);
    if (!task) return;

    switch (task->status) {
    case core::TaskStatus::Running:
    case core::TaskStatus::Exceeded:
        taskManager_.pauseTask(id);
        break;
    case core::TaskStatus::Paused:
        if (confirmStartingAlongside(id)) taskManager_.resumeTask(id);
        break;
    case core::TaskStatus::Finished:
    case core::TaskStatus::Cancelled:
    case core::TaskStatus::Pending:
    case core::TaskStatus::Scheduled:
        if (confirmStartingAlongside(id)) taskManager_.startTask(id);
        break;
    default:
        break;
    }
    saveAll();
}

void App::finishTask(std::uint64_t id) {
    if (id == 0) return;
    if (taskManager_.finishTask(id)) {
        if (const auto* task = taskManager_.findTask(id)) {
            historyManager_.addFromTask(*task);
            historyManager_.pruneOlderThanDays(settings_.historyDays);
        }
        saveAll();
    }
}

void App::pinTask(std::uint64_t id) {
    if (id != 0 && taskManager_.pinTask(id)) saveAll();
}

void App::duplicateTask(std::uint64_t id) {
    if (id != 0 && taskManager_.duplicateTask(id)) saveAll();
}

void App::reopenTask(std::uint64_t id) {
    if (id != 0 && taskManager_.reopenTask(id)) saveAll();
}

void App::deleteTask(std::uint64_t id) {
    if (id == 0) return;
    if (MessageBoxW(mainWindow_.hwnd(), L"Delete this task?", L"YuTask", MB_YESNO | MB_ICONQUESTION) == IDYES) {
        taskManager_.removeTask(id);
        saveAll();
    }
}

void App::pauseAllTasks() {
    taskManager_.pauseAll();
    saveAll();
}

void App::toggleOverlay() {
    settings_.showOverlay = !settings_.showOverlay;
    overlayWindow_.show(settings_.showOverlay);
    saveAll();
}

void App::openMainWindow() {
    // The overlay popup is now the primary and advanced UI.
    // Keep the old Win32 window compiled as a fallback, but do not show it from normal flows.
    settings_.showOverlay = true;
    overlayWindow_.show(true);
    overlayWindow_.openSettingsPanel();
    saveAll();
}

void App::applySettings() {
    overlayWindow_.applySettings(settings_);
    repositionOverlay();
    overlayWindow_.show(settings_.showOverlay);
    hotkeys_.registerFromSettings(settings_);
    saveAll();
}

void App::saveAll() {
    jsonStore_.saveSettings(settings_);
    jsonStore_.saveTasks(taskManager_.tasks());
    jsonStore_.saveHistory(historyManager_.records());
    if (mainWindow_.hwnd()) mainWindow_.refreshTasks();
    updateOverlayText();
}

LRESULT CALLBACK App::HostWndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    auto* self = reinterpret_cast<App*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (msg == WM_NCCREATE) {
        auto* cs = reinterpret_cast<CREATESTRUCTW*>(lparam);
        self = reinterpret_cast<App*>(cs->lpCreateParams);
        if (!self) return FALSE;
        self->hostHwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
        return TRUE;
    }
    return self ? self->handleHostMessage(hwnd, msg, wparam, lparam) : DefWindowProcW(hwnd, msg, wparam, lparam);
}

LRESULT App::handleHostMessage(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam) {
    switch (msg) {
    case WM_TIMER:
        if (wparam == 1) {
            timerEngine_.tick();
            updateOverlayText();
        }
        return 0;
    case WM_COMMAND:
        handleTrayCommand(LOWORD(wparam));
        return 0;
    case WM_HOTKEY:
        handleHotkey(static_cast<int>(wparam));
        return 0;
    case WM_YUTASK_TRAY:
        if (LOWORD(lparam) == WM_LBUTTONUP) openMainWindow();
        else if (LOWORD(lparam) == WM_RBUTTONUP) trayIcon_.showMenu(hostHwnd_);
        return 0;
    case WM_YUTASK_OVERLAY_OPEN:
        openMainWindow();
        return 0;
    case WM_YUTASK_OVERLAY_QUICK_STOPWATCH:
        createTask(L"", core::TaskMode::Stopwatch, 0, true, false, 0);
        return 0;
    case WM_YUTASK_OVERLAY_QUICK_COUNTDOWN:
        createTask(L"", core::TaskMode::Countdown, 25 * 60, true, false, 0);
        return 0;
    case WM_YUTASK_OVERLAY_PLAY_PAUSE: {
        const auto* task = taskManager_.overlayTask();
        playPauseTask(task ? task->id : 0);
        return 0;
    }
    case WM_YUTASK_OVERLAY_FINISH: {
        const auto* task = taskManager_.overlayTask();
        finishTask(task ? task->id : 0);
        return 0;
    }
    case WM_YUTASK_OVERLAY_PAUSE_ALL:
        pauseAllTasks();
        return 0;
    case WM_YUTASK_OVERLAY_OPEN_ADVANCED:
        overlayWindow_.openSettingsPanel();
        return 0;
    case WM_YUTASK_OVERLAY_SET_BG_OPACITY: {
        settings_.backgroundOpacity = clampPercent(wparam) / 100.0;
        applySettings();
        return 0;
    }
    case WM_YUTASK_OVERLAY_SET_TEXT_OPACITY: {
        settings_.textOpacity = clampPercent(wparam) / 100.0;
        applySettings();
        return 0;
    }
    case WM_YUTASK_OVERLAY_SET_BLUR_STRENGTH: {
        settings_.blurStrength = clampPercent(wparam);
        settings_.blurEnabled = settings_.blurStrength > 0;
        applySettings();
        return 0;
    }
    case WM_YUTASK_OVERLAY_SET_VISUAL_MODE: {
        settings_.visualMode = visualModeKeyFromIndex(static_cast<int>(wparam));
        settings_.blurEnabled = settings_.visualMode != L"solid" && settings_.blurStrength > 0;
        applySettings();
        return 0;
    }
    case WM_YUTASK_OVERLAY_CYCLE_COLOR: {
        const int colorId = static_cast<int>(wparam);
        if (colorId == 0) settings_.backgroundColor = cyclePaletteColor(settings_.backgroundColor, 0);
        else if (colorId == 1) settings_.textColor = cyclePaletteColor(settings_.textColor, 1);
        else if (colorId == 2) settings_.accentColor = cyclePaletteColor(settings_.accentColor, 2);
        else if (colorId == 3) settings_.borderColor = cyclePaletteColor(settings_.borderColor, 3);
        applySettings();
        return 0;
    }
    case WM_YUTASK_OVERLAY_SET_LANGUAGE: {
        settings_.language = languageKeyFromIndex(static_cast<int>(wparam));
        applySettings();
        return 0;
    }
    case WM_YUTASK_OVERLAY_SET_POSITION: {
        settings_.overlayPosition = overlayPositionKeyFromIndex(static_cast<int>(wparam));
        applySettings();
        return 0;
    }
    case WM_YUTASK_OVERLAY_TOGGLE_CLICK_THROUGH:
        settings_.clickThrough = !settings_.clickThrough;
        applySettings();
        return 0;
    case WM_YUTASK_OVERLAY_TOGGLE_HOVER_BOOST:
        settings_.hoverBoost = !settings_.hoverBoost;
        applySettings();
        return 0;
    case WM_YUTASK_OVERLAY_TOGGLE_ALWAYS_TOP:
        settings_.alwaysOnTop = !settings_.alwaysOnTop;
        applySettings();
        return 0;
    case WM_YUTASK_OVERLAY_TOGGLE_FULLSCREEN:
        settings_.allowFullscreenOverlay = !settings_.allowFullscreenOverlay;
        applySettings();
        return 0;
    case WM_YUTASK_OVERLAY_DRAGGED: {
        RECT rc{};
        GetWindowRect(overlayWindow_.hwnd(), &rc);
        settings_.overlayPosition = L"manual";
        settings_.manualX = rc.left;
        settings_.manualY = rc.top;
        if (mainWindow_.hwnd()) mainWindow_.refreshSettingsControls();
        saveAll();
        return 0;
    }
    case WM_DISPLAYCHANGE:
        repositionOverlay();
        return 0;
    case WM_POWERBROADCAST: {
        const auto event = PowerMonitor::translateMessage(wparam);
        if (event == PowerMonitor::Event::Suspend) {
            pauseAllTasks();
        } else if (event == PowerMonitor::Event::Resume) {
            notify(L"YuTask", L"Tasks were paused during Windows sleep/suspend.", true);
        }
        return TRUE;
    }
    case WM_QUERYENDSESSION:
        saveAll();
        return TRUE;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wparam, lparam);
    }
}

bool App::createHostWindow() {
    WNDCLASSW wc{};
    wc.lpfnWndProc = App::HostWndProc;
    wc.hInstance = instance_;
    wc.lpszClassName = L"YuTaskHostWindow";

    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        return false;
    }

    hostHwnd_ = CreateWindowExW(0, wc.lpszClassName, L"YuTaskHost", WS_OVERLAPPED,
        0, 0, 1, 1, nullptr, nullptr, instance_, this);
    return hostHwnd_ != nullptr;
}

void App::loadData() {
    jsonStore_.loadSettings(settings_);

    std::vector<core::Task> tasks;
    if (jsonStore_.loadTasks(tasks)) {
        taskManager_.setTasks(std::move(tasks));
    } else {
        storage::Storage::backupCorruptedFile(storage_.tasksPath());
    }

    std::vector<core::HistoryRecord> history;
    if (jsonStore_.loadHistory(history)) {
        historyManager_.setRecords(std::move(history));
        historyManager_.pruneOlderThanDays(settings_.historyDays);
    } else {
        storage::Storage::backupCorruptedFile(storage_.historyPath());
    }

    if (settings_.restoreState) {
        taskManager_.restoreRunningAsPaused();
    }
}

void App::wireCallbacks() {
    taskManager_.setOnChanged([this]() {
        updateOverlayText();
        if (mainWindow_.hwnd()) mainWindow_.refreshTasks();
        jsonStore_.saveTasks(taskManager_.tasks());
    });

    taskManager_.setOnExceeded([this](const core::Task& task) {
        std::wstring message = task.name + (settings_.language == L"pt" ? L" estourou o limite." : L" exceeded the limit.");
        notify(L"Limit exceeded", message, true);
    });

    taskManager_.setOnAutoStarted([this](const core::Task& task) {
        std::wstring message = task.name + (settings_.language == L"pt" ? L" iniciou automaticamente." : L" started automatically.");
        notify(L"Task started", message, true);
    });
}

void App::updateOverlayText() {
    const auto* task = taskManager_.overlayTask();
    overlayWindow_.setText(task ? core::format_task_for_overlay(*task) : (settings_.language == L"pt" ? L"YuTask · sem task ativa" : L"YuTask · no active task"));
}

void App::repositionOverlay() {
    const RECT rect = monitorManager_.resolveOverlayRect(settings_.overlayPosition,
        settings_.monitorIndex, settings_.manualX, settings_.manualY, overlayWindow_.preferredSize());
    overlayWindow_.moveTo(rect);
}

void App::notify(const std::wstring& title, const std::wstring& message, bool blink) {
    trayIcon_.notify(title, message);
    if (blink && settings_.visualAlert) overlayWindow_.startBlink(settings_.blinkCount);
    if (settings_.soundEnabled) MessageBeep(MB_ICONINFORMATION);
}

bool App::confirmStartingAlongside(std::uint64_t taskId) {
    bool anotherRunning = false;
    for (const auto& task : taskManager_.tasks()) {
        if (task.id != taskId && (task.status == core::TaskStatus::Running || task.status == core::TaskStatus::Exceeded)) {
            anotherRunning = true;
            break;
        }
    }
    if (!anotherRunning) return true;

    const int result = MessageBoxW(mainWindow_.hwnd(),
        settings_.language == L"pt"
            ? L"Já existe outra task rodando.\n\nSim: manter ambas rodando\nNão: pausar as atuais e iniciar esta\nCancelar: cancelar ação"
            : L"Another task is already running.\n\nYes: keep both running\nNo: pause the current tasks and start this one\nCancel: cancel action",
        L"YuTask", MB_YESNOCANCEL | MB_ICONQUESTION);
    if (result == IDYES) return true;
    if (result == IDNO) {
        taskManager_.pauseAll();
        return true;
    }
    return false;
}

void App::handleHotkey(int id) {
    const auto* overlay = taskManager_.overlayTask();
    const std::uint64_t taskId = overlay ? overlay->id : 0;
    switch (id) {
    case HotkeyPlayPause:
        playPauseTask(taskId);
        break;
    case HotkeyFinish:
        finishTask(taskId);
        break;
    case HotkeyToggleOverlay:
        toggleOverlay();
        break;
    case HotkeyOpenMain:
        openMainWindow();
        break;
    case HotkeyEmergency:
        settings_.showOverlay = true;
        settings_.backgroundOpacity = std::max(settings_.backgroundOpacity, 0.35);
        overlayWindow_.show(true);
        applySettings();
        openMainWindow();
        break;
    default:
        break;
    }
}

void App::handleTrayCommand(UINT id) {
    switch (id) {
    case TrayOpenMain:
        openMainWindow();
        break;
    case TrayPauseAll:
        pauseAllTasks();
        break;
    case TrayToggleOverlay:
        toggleOverlay();
        break;
    case TrayHistory:
        openMainWindow();
        break;
    case TraySettings:
        openMainWindow();
        break;
    case TrayExit:
        saveAll();
        PostQuitMessage(0);
        break;
    default:
        break;
    }
}

} // namespace yutask::app

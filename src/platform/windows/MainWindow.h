#pragma once

#include <cstdint>
#include <windows.h>

namespace yutask::app { class App; }

namespace yutask::platform::windows {

class MainWindow {
public:
    bool create(HINSTANCE instance, yutask::app::App* app);
    void show(int cmd = SW_SHOWNORMAL);
    void hide();
    void refreshTasks();
    void refreshSettingsControls();
    HWND hwnd() const { return hwnd_; }

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wparam, LPARAM lparam);
    LRESULT handleMessage(UINT msg, WPARAM wparam, LPARAM lparam);
    void createControls();
    void layoutControls(int width, int height);
    void paintBackground();
    void syncSettingsToControls();
    void applySettingsFromControls();
    std::uint64_t selectedTaskId() const;
    void addTaskFromControls();
    void showHistory();
    void showSettings();
    void updateButtonStates();

    HWND hwnd_ = nullptr;
    HINSTANCE instance_ = nullptr;
    yutask::app::App* app_ = nullptr;
    HFONT uiFont_ = nullptr;
    HFONT titleFont_ = nullptr;
    HFONT smallFont_ = nullptr;
    HBRUSH bgBrush_ = nullptr;
    HBRUSH panelBrush_ = nullptr;
    HBRUSH editBrush_ = nullptr;
};

} // namespace yutask::platform::windows

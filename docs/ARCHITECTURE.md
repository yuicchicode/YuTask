# YuTask Architecture

## Overview

YuTask is a Windows-only desktop app built with C++17 and the Win32 API. The architecture keeps the task/timer core separated from Windows-specific UI and integration code.

```text
src/
  app/                  App orchestration, message loop and module integration
  core/                 Task, TaskManager, TimerEngine, HistoryManager
  platform/windows/     Overlay, tray, hotkeys, power events, monitors and fallback window
  storage/              Local JSON persistence
  ui/                   Theme and localization helpers
```

## Startup flow

1. `wWinMain` creates `App`.
2. `App` acquires a named mutex to prevent multiple instances.
3. `settings.json`, `tasks.json` and `history.json` are loaded.
4. Tasks that were running before shutdown are restored as paused.
5. An invisible host window is created to receive timers, hotkeys, tray events and Windows events.
6. The overlay is created as a topmost layered popup tool window.
7. The overlay popup is the primary UI.
8. The old main window remains compiled as a fallback/debug panel.
9. A one-second host timer calls `TimerEngine::tick()`.

## Core modules

### Task

Data model for task id, name, mode, limit, elapsed time, status, scheduling flags and overlay pin state.

### TaskManager

Owns task lifecycle:

- create/delete;
- start/pause/resume/finish;
- duplicate/reopen;
- pin task to overlay;
- auto-start scheduled tasks;
- detect exceeded limits;
- allow multiple running tasks.

### TimerEngine

Small wrapper that keeps time ticking separate from the application shell.

### HistoryManager

Creates history records when tasks finish and prunes old records based on settings.

## Windows platform layer

### OverlayWindow

Implemented as a `WS_POPUP` window using `WS_EX_TOPMOST`, `WS_EX_LAYERED`, `WS_EX_TOOLWINDOW` and `WS_EX_NOACTIVATE`.

Important behavior:

- `WM_NCHITTEST` returns `HTTRANSPARENT` outside interactive areas when click-through is enabled.
- The gear/control area opens the compact popup.
- Manual mode enables dragging through a handle.
- Visual modes include Light, Blur and experimental Acrylic.
- Visual settings are applied from `settings.json`.
- Language can be switched directly from the System tab.

### TrayIcon

Creates the Windows system tray icon and context menu.

### HotkeyManager

Registers global hotkeys from user settings.

### PowerMonitor

Translates suspend/resume Windows power events so active tasks can be paused when the machine sleeps.

### MonitorManager

Computes fixed overlay positions and handles monitor/resolution changes.

## Storage

Data is stored locally beside the executable:

```text
data/settings.json
data/tasks.json
data/history.json
lang/en.json
lang/pt.json
```

The JSON parser/writer is intentionally simple to keep the MVP dependency-free.

## Localization

English is the default language. The current UI supports English and Portuguese in the overlay popup flow. The selected language is saved in:

```json
{
  "language": "en"
}
```

Supported values:

```text
en
pt
```

## Visual rendering notes

The visual system intentionally avoids Windows App SDK/WinUI to keep the app light. Acrylic mode uses Win32 composition behavior and is experimental. If it behaves differently on a specific Windows version, the app can fall back to Blur or Light mode.

## Known technical trade-offs

- No heavy UI framework.
- No installer yet.
- No code signing yet.
- Acrylic/blur behavior may vary by Windows version and driver.
- Fullscreen overlays are best-effort only.
- Localization coverage is still expanding.

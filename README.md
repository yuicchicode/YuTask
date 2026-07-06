# YuTask

YuTask is a lightweight native Windows desktop app built with **C++17 + Win32 API**. It is a floating task timer designed to stay almost invisible on screen while still showing the active task and elapsed/remaining time.

The goal is to keep the app small, fast, offline-first and easy to build. No Electron, Chromium, Node.js, Qt or heavy UI framework is used.

> Status: MVP / experimental. The app builds and runs on Windows, but the overlay visual system, Acrylic/blur behavior and UX details are still evolving.

---

## What it does

YuTask shows a small always-on-top overlay such as:

```text
Task 1 · 00:43:12
```

When a task has a countdown limit and exceeds it, the overlay can show the exceeded time:

```text
Task 1 · +00:04:17
```

Hover the overlay and click the gear icon to open the compact popup. The popup is attached to the overlay, so the normal workflow does not depend on a traditional Windows window.

---

## Current features

- Native Windows app.
- C++17 + Win32 API.
- CMake project.
- No Electron, Chromium, Node.js, Qt or heavy framework.
- System tray icon.
- Single-instance guard.
- Floating always-on-top overlay.
- Compact overlay popup with tabs.
- Stopwatch tasks.
- Countdown tasks.
- Quick actions: create, play/pause, finish, pause all.
- Multiple tasks.
- Pinned task in the overlay.
- Local JSON persistence.
- Basic local history.
- Configurable global hotkeys.
- Configurable overlay positions.
- Manual drag mode.
- Click-through mode.
- Visual settings through sliders.
- Background/text/accent/border color presets.
- Lightweight, Blur and experimental Acrylic visual modes.
- Language selector: English / Portuguese.
- English is the default language.

---

## Project structure

```text
YuTask/
  CMakeLists.txt
  README.md
  .gitignore
  data/
    settings.json
    tasks.json
    history.json
  docs/
    BUILD.md
    ARCHITECTURE.md
  lang/
    en.json
    pt.json
  src/
    main.cpp
    app/
      App.cpp
      App.h
    core/
      Task.cpp
      Task.h
      TaskManager.cpp
      TaskManager.h
      TimerEngine.cpp
      TimerEngine.h
      HistoryManager.cpp
      HistoryManager.h
    platform/windows/
      OverlayWindow.cpp
      OverlayWindow.h
      MainWindow.cpp
      MainWindow.h
      TrayIcon.cpp
      TrayIcon.h
      HotkeyManager.cpp
      HotkeyManager.h
      PowerMonitor.cpp
      PowerMonitor.h
      MonitorManager.cpp
      MonitorManager.h
      SingleInstance.cpp
      SingleInstance.h
      WindowMessages.h
    storage/
      Storage.cpp
      Storage.h
      JsonStore.cpp
      JsonStore.h
    ui/
      Theme.cpp
      Theme.h
      Localization.cpp
      Localization.h
```

---

## Requirements

You need:

- Windows 10 or Windows 11.
- Microsoft C++ compiler through Visual Studio or Build Tools.
- CMake.
- Ninja, recommended.

Recommended setup:

- Visual Studio 2026 / Build Tools 2026, or Visual Studio 2022 if you already have it.
- Workload: **Desktop development with C++**.
- CMake 4.2+ if you want the Visual Studio 2026 generator.
- Ninja for the simplest build flow.

---

## Installing the build tools on Windows

### 1. Install Visual Studio or Build Tools

Download from the official Microsoft website:

```text
https://visualstudio.microsoft.com/downloads/
```

Install either:

- **Visual Studio Community**, or
- **Build Tools for Visual Studio**.

During installation, enable this workload:

```text
Desktop development with C++
```

This installs MSVC, the Windows SDK and the command-line build tools.

### 2. Install CMake

Using PowerShell:

```powershell
winget install -e --id Kitware.CMake
```

Or download it from:

```text
https://cmake.org/download/
```

Close and reopen the terminal, then test:

```powershell
cmake --version
```

### 3. Install Ninja

Using PowerShell:

```powershell
winget install -e --id Ninja-build.Ninja
```

Or download it from:

```text
https://github.com/ninja-build/ninja/releases
```

Then test:

```powershell
ninja --version
```

---

## Verify the C++ environment

Open one of these from the Start Menu:

```text
Developer PowerShell for VS
```

or:

```text
x64 Native Tools Command Prompt for VS
```

Then run:

```powershell
cl
```

If the compiler is available, you should see something like:

```text
Microsoft (R) C/C++ Optimizing Compiler
```

If `cl` is not recognized, either the C++ workload is missing or you opened a regular PowerShell instead of the Visual Studio developer terminal.

---

## Build with Ninja

This is the recommended path.

Open **Developer PowerShell for VS** or **x64 Native Tools Command Prompt**, then go to the project folder:

```powershell
cd C:\Users\YourUser\Documents\Projects\YuTask
```

Clean any previous build:

```powershell
Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue
```

Configure:

```powershell
cmake -S . -B build -G Ninja
```

Build:

```powershell
cmake --build build
```

Run:

```powershell
.\build\YuTask.exe
```

---

## Build with Visual Studio 2026

Use this if you want a Visual Studio solution/project generated by CMake.

> The `Visual Studio 18 2026` generator requires a recent CMake version. If CMake does not recognize it, update CMake or use Ninja.

```powershell
Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

Run:

```powershell
.\build\Release\YuTask.exe
```

---

## Build with Visual Studio 2022

Use this only if Visual Studio 2022 is installed.

```powershell
Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

Run:

```powershell
.\build\Release\YuTask.exe
```

---

## Open the project in Visual Studio

You can also open the folder directly:

1. Open Visual Studio.
2. Choose **Open a local folder**.
3. Select the `YuTask` folder.
4. Visual Studio should detect `CMakeLists.txt`.
5. Select an x64 configuration.
6. Build and run.

For this project, Ninja from the Visual Studio developer terminal is usually more predictable.

---

## How to use

1. Run `YuTask.exe`.
2. A small floating timer appears on screen.
3. Hover the overlay.
4. Click the gear icon.
5. Use the compact popup to create or control tasks.

The app also lives in the Windows system tray.

---

## Overlay popup

The popup has four tabs:

- **Tasks**: quick task controls.
- **Visual**: visual mode, opacity sliders, blur strength and colors.
- **System**: behavior options and language selector.
- **Position**: fixed positions and manual drag mode.

### Language selector

English is the default language.

To switch language:

1. Hover the overlay.
2. Click the gear icon.
3. Open the **System** tab.
4. Choose **English** or **Português**.

The setting is saved in `data/settings.json`:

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

---

## Default hotkeys

```text
Ctrl + Alt + P  -> Play/Pause active task
Ctrl + Alt + F  -> Finish active task
Ctrl + Alt + H  -> Show/hide overlay
Ctrl + Alt + O  -> Open/expand overlay controls
Ctrl + Alt + E  -> Emergency: force overlay visible
```

Supported hotkey text format:

```text
Ctrl+Alt+P
Ctrl+Alt+Shift+P
Ctrl+Alt+F1
Ctrl+Shift+Space
Ctrl+Alt+Escape
```

If another application already uses a hotkey, Windows may reject the registration.

---

## Local data

YuTask stores local files next to the executable:

```text
data/settings.json
data/tasks.json
data/history.json
```

The CMake build copies the `data` folder to the output directory after build.

To reset the app during development, close YuTask and delete the runtime files from:

```text
build/data/
build/Release/data/
```

---

## Visual modes

YuTask currently supports:

- **Light**: stable lightweight mode.
- **Blur**: Win32 composition blur attempt.
- **Acrylic**: experimental Acrylic-like composition mode.

The Acrylic mode is intentionally experimental. It avoids Windows App SDK/WinUI to keep the app light, but behavior can vary by Windows version, GPU driver, transparency settings, company policy, and fullscreen mode.

If Acrylic looks broken, use **Blur** or **Light**.

---

## Common issues

### `Generator Visual Studio 17 2022 could not find any instance of Visual Studio`

You are asking CMake to use Visual Studio 2022, but it is not installed.

Use Ninja:

```powershell
cmake -S . -B build -G Ninja
cmake --build build
```

Or, if you have Visual Studio 2026:

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
```

### `Visual Studio 18 2026` does not appear in CMake

Your CMake is probably too old.

Update CMake:

```powershell
winget upgrade -e --id Kitware.CMake
```

Then reopen the terminal and check:

```powershell
cmake --version
cmake --help
```

### `cl` is not recognized

Open the Visual Studio developer terminal instead of regular PowerShell.

If it still fails, open **Visual Studio Installer**, click **Modify**, and enable:

```text
Desktop development with C++
```

### Windows blocked the `.exe`

YuTask is not code-signed yet, so Windows may block it.

Try:

1. Right-click `YuTask.exe`.
2. Open **Properties**.
3. Check **Unblock**, if available.
4. Click **Apply**.

If SmartScreen appears, choose **More info** and then **Run anyway** only if you trust your local build.

---

## Known limitations

- The Acrylic mode uses Win32 composition behavior that can vary across Windows versions.
- Fullscreen/game overlays are not guaranteed in all scenarios.
- The old fallback main window still exists in source, but the overlay popup is the intended primary UI.
- The localization is currently implemented for the overlay/main flow first; deeper system messages may still need refinement.
- No installer or code signing yet.

---

## Contributing

This is an early MVP. Contributions are welcome around:

- overlay rendering quality;
- per-pixel alpha rendering;
- Acrylic fallback behavior;
- UI/UX polish;
- localization coverage;
- Windows packaging/signing;
- memory and CPU profiling.

Suggested workflow:

```powershell
git clone <repo-url>
cd YuTask
cmake -S . -B build -G Ninja
cmake --build build
.\build\YuTask.exe
```

---

## License

No license has been selected yet. Add a `LICENSE` file before publishing if you want others to reuse or contribute under clear terms.

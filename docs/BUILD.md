# Build Guide

This project targets Windows and uses C++17, Win32 API, CMake and MSVC.

## Install requirements

Install Visual Studio Community or Build Tools from:

```text
https://visualstudio.microsoft.com/downloads/
```

Enable this workload:

```text
Desktop development with C++
```

Install CMake:

```powershell
winget install -e --id Kitware.CMake
```

Install Ninja:

```powershell
winget install -e --id Ninja-build.Ninja
```

## Recommended build

Open **Developer PowerShell for VS** or **x64 Native Tools Command Prompt for VS**.

```powershell
cd C:\path\to\YuTask
Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue
cmake -S . -B build -G Ninja
cmake --build build
.\build\YuTask.exe
```

## Visual Studio 2026 generator

Requires a recent CMake version.

```powershell
Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue
cmake -S . -B build -G "Visual Studio 18 2026" -A x64
cmake --build build --config Release
.\build\Release\YuTask.exe
```

## Visual Studio 2022 generator

Use only if Visual Studio 2022 is installed.

```powershell
Remove-Item -Recurse -Force build -ErrorAction SilentlyContinue
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
.\build\Release\YuTask.exe
```

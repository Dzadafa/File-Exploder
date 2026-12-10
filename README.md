# File Exploder

[![C++20 & NASM CI Tests](https://github.com/Dzadafa/File-Exploder/actions/workflows/ci.yml/badge.svg)](https://github.com/Dzadafa/File-Exploder/actions/workflows/ci.yml)
![C++20](https://img.shields.io/badge/C%2B%2B-20-blue.svg)
![NASM x64](https://img.shields.io/badge/Assembly-NASM%20x64-orange.svg)
![Platform](https://img.shields.io/badge/Platform-Windows%20x64-lightgrey.svg)

A lightweight native Windows file manager built with modern **C++20**, **Win32 API**, **NT Native API (`NtQueryDirectoryFile`)**, and **NASM x34 assembly**, featuring automated unit testing via **GoogleTest**, **CTest**, and **GitHub Actions**.

## Features

* **Kernel-Level Directory Enumeration:** Uses `NtQueryDirectoryFile` from `ntdll.dll` for bulk directory scanning without persistent disk caches.
* **Two-Stack Navigation Engine:** Supports browser-style Back/Forward traversal (`History`) with automatic forward-stack clearing on branch navigation.
* **x64 Assembly Core:** Links native NASM x64 routines (`GetCoreVersion`, `AsmComputeTotal`) directly via the Windows x64 calling convention.
* **RAII & Idiomatic C++20:** Uses `std::filesystem`, `std::span`, `std::string_view`, `std::format`, and custom `std::unique_ptr` deleters for Win32 handles and menus.

## Project Structure

```text
|-- .github/
|   `-- workflows/
|       `-- ci.yml          # GitHub Actions CI pipeline (MinGW-w64 + NASM + CTest)
|-- src/
|   |-- core.asm            # x64 NASM assembly routines
|   |-- main.cpp            # Win32 application entry point (wWinMain)
|   |-- sys/
|   |   |-- FileSystem.*    # NT native directory scanner & drive enumeration
|   |   `-- History.*       # Two-stack navigation history manager
|   `-- ui/
|       |-- FileList.*      # ListView control wrapper
|       `-- MainWindow.*    # Main application window & toolbar controls
|-- tests/
|   `-- test_main.cpp       # GoogleTest unit test suite
`-- CMakeLists.txt          # CMake build & CTest configuration
```

## Prerequisites

* **OS:** Windows 10 / 11 (x64)
* **Compiler:** MinGW-w64 (`g++` with C++20 support)
* **Assembler:** NASM (`win64` target)
* **Build System:** CMake 3.20+

## Build & Run

Configure and build both the main GUI executable and the test runner:

```cmd
cmake -B build -G "MinGW Makefiles" -DBUILD_TESTING=ON
cmake --build build --parallel
```

Launch the file manager:

```cmd
build\FileExploder.exe
```

## Automated Testing

Run the GoogleTest suite locally via CTest:

```cmd
cd build && ctest --output-on-failure --verbose
```

### Covered Test Cases

| Test Suite | Test Case | Description |
| :--- | :--- | :--- |
| `HistoryTest` | `InitialState` | Verifies initial root state and disabled Back/Forward flags |
| `HistoryTest` | `NavigationAndBranchClearing` | Validates Back/Forward traversal, duplicate suppression, and forward-stack clearing |
| `CoreAsmTest` | `VersionAndAddition` | Verifies Windows x64 ABI interop with `GetCoreVersion()` and `AsmComputeTotal()` |
| `FileSystemTest` | `GetDrivesReturnsAtLeastSystemDrive` | Confirms logical drive bitmask enumeration via `std::popcount` |
| `FileSystemTest` | `ScanDirectoryDetectsFilesAndFolders` | Tests `NtQueryDirectoryFile` scanning against temporary files and folders |
| `FileSystemTest` | `ScanNonExistentDirectoryReturnsEmpty` | Ensures invalid paths return an empty result safely |

## Continuous Integration

Every `push` and `pull_request` targeting `main` triggers `.github/workflows/ci.yml` on `windows-latest`, compiling the project with MinGW-w64 and NASM and executing `ctest --output-on-failure --verbose`.

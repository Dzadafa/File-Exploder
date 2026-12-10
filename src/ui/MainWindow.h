#pragma once

#include <windows.h>
#include <filesystem>
#include <string>
#include "FileList.h"
#include "sys/History.h"

class MainWindow {
public:
    static int Run(HINSTANCE instance, int showCmd);

    void NavigateTo(const std::filesystem::path& path);
    void NavigateUp();
    void NavigateBack();
    void NavigateForward();
    void RefreshCurrent();

private:
    static constexpr UINT_PTR kIdFileList = 1;
    static constexpr UINT_PTR kIdStatusBar = 2;
    static constexpr UINT_PTR kIdAddressBar = 3;
    static constexpr UINT_PTR kIdDriveBox = 4;
    static constexpr UINT_PTR kIdBtnBack = 5;
    static constexpr UINT_PTR kIdBtnForward = 6;
    static constexpr UINT_PTR kIdBtnUp = 7;
    static constexpr UINT_PTR kIdBtnRefresh = 8;

    FileList fileList_;
    History history_;

    HWND hwnd_{nullptr};
    HWND statusBar_{nullptr};
    HWND addressBar_{nullptr};
    HWND driveBox_{nullptr};
    HWND btnBack_{nullptr};
    HWND btnForward_{nullptr};
    HWND btnUp_{nullptr};
    HWND btnRefresh_{nullptr};
    HFONT uiFont_{nullptr};
    WNDPROC oldAddressProc_{nullptr};

    static LRESULT CALLBACK StaticWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
    static LRESULT CALLBACK AddressBarProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    LRESULT HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam);
    void OnCreate(HINSTANCE instance);
    void OnSize(int width, int height);
    void OnCommand(WPARAM wParam);
    void OnNotify(LPARAM lParam);

    void ApplyUiFont() noexcept;
    void RefreshDriveList();
    void UpdateButtons() noexcept;
    void UpdateStatusBar(std::wstring_view selectionInfo = L"");
};

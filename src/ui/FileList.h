#pragma once

#include <windows.h>
#include <commctrl.h>
#include <cstdint>
#include <filesystem>
#include <string>
#include <string_view>

class FileList {
public:
    void Create(HWND parent, HINSTANCE instance, HWND addressBar);
    void Resize(int x, int y, int width, int height) noexcept;
    void AutoSizeColumns(int totalWidth) noexcept;
    void Load(const std::filesystem::path& path);
    void OnRightClick();

    [[nodiscard]] std::filesystem::path GetTarget(int index) const;
    [[nodiscard]] int GetItemCount() const noexcept;
    [[nodiscard]] HWND GetHandle() const noexcept { return listView_; }
    [[nodiscard]] const std::filesystem::path& GetCurrentPath() const noexcept { return currentDirectory_; }

private:
    enum class MenuAction : UINT_PTR {
        Open = 1,
        Delete = 2,
        Properties = 3,
        Terminal = 4
    };

    HWND listView_{nullptr};
    HWND addressBar_{nullptr};
    HINSTANCE instance_{nullptr};
    std::filesystem::path currentDirectory_;

    void SetupImageList() noexcept;
    [[nodiscard]] std::wstring GetItemText(int index) const;
    [[nodiscard]] std::filesystem::path GetPathFromItem(int index) const;
    void DeleteItem(int index);
    void ShowProperties(int index) const;
    void OpenTerminal(int index) const;
};

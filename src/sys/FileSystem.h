#pragma once

#include <filesystem>
#include <string>
#include <string_view>
#include <vector>
#include <windows.h>

struct FileEntry {
    std::wstring name;
    std::filesystem::path fullPath;
    bool isDirectory{false};
    int iconIndex{0};
    DWORD attributes{0};
};

class FileSystem {
public:
    [[nodiscard]] static std::vector<FileEntry> ScanDirectory(const std::filesystem::path& directory);
    [[nodiscard]] static int GetFileIconIndex(std::wstring_view path, DWORD attributes) noexcept;
    [[nodiscard]] static std::vector<std::wstring> GetDrives();
};

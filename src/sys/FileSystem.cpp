#include "FileSystem.h"
#include <array>
#include <bit>
#include <cstddef>
#include <memory>
#include <shellapi.h>
#include <span>
#include <winternl.h>

namespace {

struct DirectoryEntryInfo {
    ULONG NextEntryOffset;
    ULONG FileIndex;
    LARGE_INTEGER CreationTime;
    LARGE_INTEGER LastAccessTime;
    LARGE_INTEGER LastWriteTime;
    LARGE_INTEGER ChangeTime;
    LARGE_INTEGER EndOfFile;
    LARGE_INTEGER AllocationSize;
    ULONG FileAttributes;
    ULONG FileNameLength;
    WCHAR FileName[1];
};

constexpr NTSTATUS kStatusSuccess = 0x00000000L;
constexpr NTSTATUS kStatusNoMoreFiles = static_cast<NTSTATUS>(0x80000006L);
constexpr auto kFileDirectoryInformation = static_cast<FILE_INFORMATION_CLASS>(1);
constexpr ULONG kScanBufferSize = 64 * 1024;

struct HandleCloser {
    void operator()(HANDLE handle) const noexcept {
        if (handle != nullptr && handle != INVALID_HANDLE_VALUE) {
            CloseHandle(handle);
        }
    }
};

using UniqueHandle = std::unique_ptr<void, HandleCloser>;

extern "C" NTSTATUS NTAPI NtQueryDirectoryFile(
    HANDLE FileHandle,
    HANDLE Event,
    PIO_APC_ROUTINE ApcRoutine,
    PVOID ApcContext,
    PIO_STATUS_BLOCK IoStatusBlock,
    PVOID FileInformation,
    ULONG Length,
    FILE_INFORMATION_CLASS FileInformationClass,
    BOOLEAN ReturnSingleEntry,
    PUNICODE_STRING FileName,
    BOOLEAN RestartScan
);

}

int FileSystem::GetFileIconIndex(std::wstring_view path, DWORD attributes) noexcept {
    SHFILEINFOW sfi{};
    constexpr UINT flags = SHGFI_SYSICONINDEX | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES;
    const std::wstring nullTerminatedPath{path};
    SHGetFileInfoW(nullTerminatedPath.c_str(), attributes, &sfi, sizeof(sfi), flags);
    return sfi.iIcon;
}

std::vector<std::wstring> FileSystem::GetDrives() {
    std::vector<std::wstring> drives;
    const DWORD mask = GetLogicalDrives();
    drives.reserve(std::popcount(mask));

    for (int i = 0; i < 26; ++i) {
        if ((mask & (1UL << i)) != 0) {
            const std::array<wchar_t, 4> driveName{
                static_cast<wchar_t>(L'A' + i), L':', L'\\', L'\0'
            };
            drives.emplace_back(driveName.data());
        }
    }
    return drives;
}

std::vector<FileEntry> FileSystem::ScanDirectory(const std::filesystem::path& directory) {
    std::vector<FileEntry> entries;

    UniqueHandle dirHandle{CreateFileW(
        directory.c_str(),
        FILE_LIST_DIRECTORY | SYNCHRONIZE,
        FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
        nullptr,
        OPEN_EXISTING,
        FILE_FLAG_BACKUP_SEMANTICS,
        nullptr
    )};

    if (!dirHandle || dirHandle.get() == INVALID_HANDLE_VALUE) {
        return entries;
    }

    std::vector<std::byte> buffer(kScanBufferSize);
    IO_STATUS_BLOCK ioStatus{};
    bool firstCall = true;

    while (true) {
        const NTSTATUS status = NtQueryDirectoryFile(
            dirHandle.get(),
            nullptr,
            nullptr,
            nullptr,
            &ioStatus,
            buffer.data(),
            static_cast<ULONG>(buffer.size()),
            kFileDirectoryInformation,
            FALSE,
            nullptr,
            firstCall ? TRUE : FALSE
        );

        if (status == kStatusNoMoreFiles || status != kStatusSuccess) {
            break;
        }

        std::span<const std::byte> remaining{buffer};
        while (!remaining.empty()) {
            const auto* info = reinterpret_cast<const DirectoryEntryInfo*>(remaining.data());
            const std::wstring_view fileName{
                info->FileName,
                info->FileNameLength / sizeof(WCHAR)
            };

            if (fileName != L"." && fileName != L"..") {
                FileEntry entry;
                entry.name.assign(fileName);
                entry.attributes = info->FileAttributes;
                entry.isDirectory = (info->FileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                entry.fullPath = directory / fileName;
                entry.iconIndex = GetFileIconIndex(entry.fullPath.native(), entry.attributes);
                entries.push_back(std::move(entry));
            }

            if (info->NextEntryOffset == 0) {
                break;
            }
            remaining = remaining.subspan(info->NextEntryOffset);
        }

        firstCall = false;
    }

    return entries;
}

#include "FileList.h"
#include "sys/FileSystem.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <format>
#include <memory>
#include <shellapi.h>

namespace {

struct MenuDestroyer {
    void operator()(HMENU menu) const noexcept {
        if (menu != nullptr) {
            DestroyMenu(menu);
        }
    }
};

using UniqueMenu = std::unique_ptr<std::remove_pointer_t<HMENU>, MenuDestroyer>;

constexpr std::wstring_view kParentDirLabel = L"[..]";

std::wstring FormatByteSize(std::uintmax_t bytes) {
    constexpr std::array<std::wstring_view, 5> units{L"B", L"KB", L"MB", L"GB", L"TB"};
    double size = static_cast<double>(bytes);
    std::size_t unitIndex = 0;

    while (size >= 1024.0 && unitIndex < units.size() - 1) {
        size /= 1024.0;
        ++unitIndex;
    }

    if (unitIndex == 0) {
        return std::format(L"{} B", bytes);
    }
    return std::format(L"{:.1f} {}", size, units[unitIndex]);
}

std::wstring FormatLastWriteTime(const std::filesystem::path& path) {
    std::error_code ec;
    const auto ftime = std::filesystem::last_write_time(path, ec);
    if (ec) {
        return L"-";
    }

    const auto sctp = std::chrono::clock_cast<std::chrono::system_clock>(ftime);
    const auto localTime = std::chrono::current_zone()->to_local(
        std::chrono::floor<std::chrono::minutes>(sctp)
    );
    return std::format(L"{:%Y-%m-%d %H:%M}", localTime);
}

}

void FileList::Create(HWND parent, HINSTANCE instance, HWND addressBar) {
    instance_ = instance;
    addressBar_ = addressBar;

    listView_ = CreateWindowExW(
        0,
        WC_LISTVIEWW,
        L"",
        WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SHOWSELALWAYS | LVS_SHAREIMAGELISTS,
        0, 0, 0, 0,
        parent,
        reinterpret_cast<HMENU>(1),
        instance_,
        nullptr
    );

    ListView_SetExtendedListViewStyle(
        listView_,
        LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER
    );

    SetupImageList();

    auto insertColumn = [this](int idx, std::wstring title, int width, int fmt = LVCFMT_LEFT) {
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM | LVCF_FMT;
        col.fmt = fmt;
        col.cx = width;
        col.pszText = title.data();
        ListView_InsertColumn(listView_, idx, &col);
    };

    insertColumn(0, L"Name", 380);
    insertColumn(1, L"Type", 110);
    insertColumn(2, L"Size", 100, LVCFMT_RIGHT);
    insertColumn(3, L"Date Modified", 150);
}

void FileList::SetupImageList() noexcept {
    SHFILEINFOW sfi{};
    auto* systemImageList = reinterpret_cast<HIMAGELIST>(SHGetFileInfoW(
        L"C:\\",
        0,
        &sfi,
        sizeof(SHFILEINFOW),
        SHGFI_SYSICONINDEX | SHGFI_SMALLICON
    ));
    ListView_SetImageList(listView_, systemImageList, LVSIL_SMALL);
}

void FileList::Resize(int x, int y, int width, int height) noexcept {
    if (listView_ != nullptr) {
        MoveWindow(listView_, x, y, width, height, TRUE);
        AutoSizeColumns(width);
    }
}

void FileList::AutoSizeColumns(int totalWidth) noexcept {
    if (listView_ == nullptr || totalWidth <= 0) {
        return;
    }
    constexpr int typeWidth = 110;
    constexpr int sizeWidth = 100;
    constexpr int dateWidth = 150;
    constexpr int scrollbarPadding = 24;
    const int nameWidth = std::max(180, totalWidth - typeWidth - sizeWidth - dateWidth - scrollbarPadding);

    ListView_SetColumnWidth(listView_, 0, nameWidth);
    ListView_SetColumnWidth(listView_, 1, typeWidth);
    ListView_SetColumnWidth(listView_, 2, sizeWidth);
    ListView_SetColumnWidth(listView_, 3, dateWidth);
}

int FileList::GetItemCount() const noexcept {
    return listView_ != nullptr ? ListView_GetItemCount(listView_) : 0;
}

std::wstring FileList::GetItemText(int index) const {
    std::array<wchar_t, 1024> buffer{};
    ListView_GetItemText(listView_, index, 0, buffer.data(), static_cast<int>(buffer.size()));
    return std::wstring{buffer.data()};
}

std::filesystem::path FileList::GetPathFromItem(int index) const {
    if (index == -1) {
        return currentDirectory_;
    }

    const std::wstring filename = GetItemText(index);
    if (filename == kParentDirLabel) {
        return currentDirectory_.has_parent_path()
            ? currentDirectory_.parent_path()
            : currentDirectory_;
    }

    if (filename.size() >= 2 && filename.front() == L'[' && filename.back() == L']') {
        const std::wstring_view folderName{filename.data() + 1, filename.size() - 2};
        return currentDirectory_ / folderName;
    }

    return currentDirectory_ / filename;
}

std::filesystem::path FileList::GetTarget(int index) const {
    if (index == -1) {
        return {};
    }
    return GetPathFromItem(index);
}

void FileList::Load(const std::filesystem::path& path) {
    SendMessageW(listView_, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(listView_);
    currentDirectory_ = path;

    if (addressBar_ != nullptr) {
        SetWindowTextW(addressBar_, currentDirectory_.c_str());
    }

    int index = 0;
    if (currentDirectory_.has_parent_path() && currentDirectory_ != currentDirectory_.root_path()) {
        std::wstring parentText{kParentDirLabel};
        std::wstring parentType = L"Parent Folder";
        LVITEMW lvItem{};
        lvItem.mask = LVIF_TEXT | LVIF_IMAGE;
        lvItem.iItem = index;
        lvItem.pszText = parentText.data();
        lvItem.iImage = FileSystem::GetFileIconIndex(L"dummy", FILE_ATTRIBUTE_DIRECTORY);
        ListView_InsertItem(listView_, &lvItem);
        ListView_SetItemText(listView_, index, 1, parentType.data());
        ++index;
    }

    auto files = FileSystem::ScanDirectory(currentDirectory_);
    std::ranges::sort(files, [](const FileEntry& a, const FileEntry& b) {
        if (a.isDirectory != b.isDirectory) {
            return a.isDirectory > b.isDirectory;
        }
        return _wcsicmp(a.name.c_str(), b.name.c_str()) < 0;
    });

    for (const auto& file : files) {
        std::wstring displayName = file.isDirectory
            ? std::format(L"[{}]", file.name)
            : file.name;

        LVITEMW lvItem{};
        lvItem.mask = LVIF_TEXT | LVIF_IMAGE;
        lvItem.iItem = index;
        lvItem.pszText = displayName.data();
        lvItem.iImage = file.iconIndex;
        ListView_InsertItem(listView_, &lvItem);

        std::wstring typeLabel;
        std::wstring sizeLabel;
        if (file.isDirectory) {
            typeLabel = L"Folder";
            sizeLabel = L"-";
        } else {
            const auto ext = file.fullPath.extension().wstring();
            typeLabel = ext.empty() ? L"File" : std::format(L"{} File", ext);
            std::error_code ec;
            const auto bytes = std::filesystem::file_size(file.fullPath, ec);
            sizeLabel = ec ? L"-" : FormatByteSize(bytes);
        }

        std::wstring dateLabel = FormatLastWriteTime(file.fullPath);

        ListView_SetItemText(listView_, index, 1, typeLabel.data());
        ListView_SetItemText(listView_, index, 2, sizeLabel.data());
        ListView_SetItemText(listView_, index, 3, dateLabel.data());
        ++index;
    }

    SendMessageW(listView_, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(listView_, nullptr, TRUE);
}

void FileList::DeleteItem(int index) {
    const std::filesystem::path fullPath = GetPathFromItem(index);
    if (fullPath.empty()) {
        return;
    }

    std::wstring doubleNullPath = fullPath.wstring();
    doubleNullPath.push_back(L'\0');

    SHFILEOPSTRUCTW fileOp{};
    fileOp.hwnd = listView_;
    fileOp.wFunc = FO_DELETE;
    fileOp.pFrom = doubleNullPath.c_str();
    fileOp.fFlags = FOF_ALLOWUNDO;

    if (SHFileOperationW(&fileOp) == 0 && !fileOp.fAnyOperationsAborted) {
        Load(currentDirectory_);
    }
}

void FileList::ShowProperties(int index) const {
    const std::filesystem::path fullPath = GetPathFromItem(index);
    if (fullPath.empty()) {
        return;
    }

    WIN32_FILE_ATTRIBUTE_DATA fileInfo{};
    if (GetFileAttributesExW(fullPath.c_str(), GetFileExInfoStandard, &fileInfo)) {
        const std::uint64_t size =
            (static_cast<std::uint64_t>(fileInfo.nFileSizeHigh) << 32) | fileInfo.nFileSizeLow;

        const std::wstring message = std::format(
            L"File: {}\n\nSize: {} ({} bytes)\nModified: {}\nAttributes: 0x{:X}",
            fullPath.wstring(),
            FormatByteSize(size),
            size,
            FormatLastWriteTime(fullPath),
            fileInfo.dwFileAttributes
        );

        MessageBoxW(listView_, message.c_str(), L"Properties", MB_ICONINFORMATION);
    }
}

void FileList::OpenTerminal(int index) const {
    std::filesystem::path targetDir = currentDirectory_;
    if (index != -1) {
        const std::filesystem::path itemPath = GetPathFromItem(index);
        std::error_code ec;
        if (std::filesystem::is_directory(itemPath, ec)) {
            targetDir = itemPath;
        }
    }
    ShellExecuteW(nullptr, L"open", L"cmd.exe", nullptr, targetDir.c_str(), SW_SHOWNORMAL);
}

void FileList::OnRightClick() {
    POINT pt{};
    GetCursorPos(&pt);
    POINT ptClient = pt;
    ScreenToClient(listView_, &ptClient);

    LVHITTESTINFO hitInfo{};
    hitInfo.pt = ptClient;
    ListView_HitTest(listView_, &hitInfo);

    UniqueMenu menu{CreatePopupMenu()};
    if (!menu) {
        return;
    }

    const int itemClicked = hitInfo.iItem;
    if (itemClicked != -1) {
        ListView_SetItemState(
            listView_,
            itemClicked,
            LVIS_SELECTED | LVIS_FOCUSED,
            LVIS_SELECTED | LVIS_FOCUSED
        );

        AppendMenuW(menu.get(), MF_STRING, static_cast<UINT_PTR>(MenuAction::Open), L"Open");
        AppendMenuW(menu.get(), MF_STRING, static_cast<UINT_PTR>(MenuAction::Properties), L"Properties");
        AppendMenuW(menu.get(), MF_STRING, static_cast<UINT_PTR>(MenuAction::Terminal), L"Open Terminal Here");
        AppendMenuW(menu.get(), MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu.get(), MF_STRING, static_cast<UINT_PTR>(MenuAction::Delete), L"Delete");
    } else {
        AppendMenuW(menu.get(), MF_STRING, static_cast<UINT_PTR>(MenuAction::Terminal), L"Open Terminal Here");
    }

    const auto selection = static_cast<MenuAction>(TrackPopupMenu(
        menu.get(),
        TPM_RETURNCMD | TPM_RIGHTBUTTON,
        pt.x,
        pt.y,
        0,
        listView_,
        nullptr
    ));

    switch (selection) {
        case MenuAction::Open: {
            NMITEMACTIVATE nm{};
            nm.hdr.hwndFrom = listView_;
            nm.hdr.idFrom = 1;
            nm.hdr.code = NM_DBLCLK;
            nm.iItem = itemClicked;
            SendMessageW(GetParent(listView_), WM_NOTIFY, 1, reinterpret_cast<LPARAM>(&nm));
            break;
        }
        case MenuAction::Delete:
            DeleteItem(itemClicked);
            break;
        case MenuAction::Properties:
            ShowProperties(itemClicked);
            break;
        case MenuAction::Terminal:
            OpenTerminal(itemClicked);
            break;
    }
}

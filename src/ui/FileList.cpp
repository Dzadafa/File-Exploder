#include "FileList.h"
#include "sys/FileSystem.h"
#include <array>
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

    SetupImageList();

    std::wstring columnTitle = L"Name";
    LVCOLUMNW lvCol{};
    lvCol.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    lvCol.cx = 600;
    lvCol.pszText = columnTitle.data();
    ListView_InsertColumn(listView_, 0, &lvCol);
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
    }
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
    ListView_DeleteAllItems(listView_);
    currentDirectory_ = path;

    if (addressBar_ != nullptr) {
        SetWindowTextW(addressBar_, currentDirectory_.c_str());
    }

    int index = 0;
    if (currentDirectory_.has_parent_path() && currentDirectory_ != currentDirectory_.root_path()) {
        std::wstring parentText{kParentDirLabel};
        LVITEMW lvItem{};
        lvItem.mask = LVIF_TEXT | LVIF_IMAGE;
        lvItem.iItem = index++;
        lvItem.pszText = parentText.data();
        lvItem.iImage = FileSystem::GetFileIconIndex(L"dummy", FILE_ATTRIBUTE_DIRECTORY);
        ListView_InsertItem(listView_, &lvItem);
    }

    const auto files = FileSystem::ScanDirectory(currentDirectory_);
    for (const auto& file : files) {
        std::wstring displayName = file.isDirectory
            ? std::format(L"[{}]", file.name)
            : file.name;

        LVITEMW lvItem{};
        lvItem.mask = LVIF_TEXT | LVIF_IMAGE;
        lvItem.iItem = index++;
        lvItem.pszText = displayName.data();
        lvItem.iImage = file.iconIndex;

        ListView_InsertItem(listView_, &lvItem);
    }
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
            L"File: {}\n\nSize: {} bytes\nAttributes: {}",
            fullPath.wstring(),
            size,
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

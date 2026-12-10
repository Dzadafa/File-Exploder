#include "MainWindow.h"
#include "sys/FileSystem.h"
#include <array>
#include <commctrl.h>
#include <format>
#include <objbase.h>
#include <shellapi.h>

extern "C" int GetCoreVersion();

namespace {

struct ComInitializer {
    HRESULT result{CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)};
    ~ComInitializer() noexcept {
        if (SUCCEEDED(result)) {
            CoUninitialize();
        }
    }
    ComInitializer(const ComInitializer&) = delete;
    ComInitializer& operator=(const ComInitializer&) = delete;
    ComInitializer() = default;
};

}

LRESULT CALLBACK MainWindow::AddressBarProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    auto* self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (self == nullptr) {
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }

    switch (msg) {
        case WM_KEYDOWN:
            if (wParam == VK_RETURN) {
                const int len = GetWindowTextLengthW(hwnd);
                std::wstring text(static_cast<std::size_t>(len) + 1, L'\0');
                GetWindowTextW(hwnd, text.data(), len + 1);
                text.resize(static_cast<std::size_t>(len));
                self->NavigateTo(text);
                return 0;
            }
            break;
        case WM_CHAR:
            if (wParam == VK_RETURN) {
                return 0;
            }
            break;
    }
    return CallWindowProcW(self->oldAddressProc_, hwnd, msg, wParam, lParam);
}

void MainWindow::ApplyUiFont() noexcept {
    NONCLIENTMETRICSW ncm{};
    ncm.cbSize = sizeof(NONCLIENTMETRICSW);
    if (SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(NONCLIENTMETRICSW), &ncm, 0) != FALSE) {
        uiFont_ = CreateFontIndirectW(&ncm.lfMessageFont);
    }

    if (uiFont_ == nullptr) {
        return;
    }

    for (HWND ctrl : {btnBack_, btnForward_, btnUp_, btnRefresh_, driveBox_, addressBar_, statusBar_, fileList_.GetHandle()}) {
        if (ctrl != nullptr) {
            SendMessageW(ctrl, WM_SETFONT, reinterpret_cast<WPARAM>(uiFont_), TRUE);
        }
    }
}

void MainWindow::RefreshDriveList() {
    SendMessageW(driveBox_, CB_RESETCONTENT, 0, 0);
    for (const auto& drive : FileSystem::GetDrives()) {
        SendMessageW(driveBox_, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(drive.c_str()));
    }
    SendMessageW(driveBox_, CB_SETCURSEL, 0, 0);
}

void MainWindow::UpdateButtons() noexcept {
    EnableWindow(btnBack_, history_.CanGoBack() ? TRUE : FALSE);
    EnableWindow(btnForward_, history_.CanGoForward() ? TRUE : FALSE);

    const auto& current = fileList_.GetCurrentPath();
    const bool canGoUp = current.has_parent_path() && current != current.root_path();
    EnableWindow(btnUp_, canGoUp ? TRUE : FALSE);
}

void MainWindow::UpdateStatusBar(std::wstring_view selectionInfo) {
    if (statusBar_ == nullptr) {
        return;
    }

    const int count = fileList_.GetItemCount();
    const std::wstring leftText = std::format(L"  {} item(s)", count);
    const std::wstring rightText = selectionInfo.empty()
        ? std::format(L"  {}", fileList_.GetCurrentPath().wstring())
        : std::format(L"  {}", selectionInfo);

    SendMessageW(statusBar_, SB_SETTEXTW, 0, reinterpret_cast<LPARAM>(leftText.c_str()));
    SendMessageW(statusBar_, SB_SETTEXTW, 1, reinterpret_cast<LPARAM>(rightText.c_str()));
}

void MainWindow::NavigateTo(const std::filesystem::path& path) {
    std::error_code ec;
    if (!std::filesystem::exists(path, ec) || !std::filesystem::is_directory(path, ec)) {
        SetWindowTextW(addressBar_, fileList_.GetCurrentPath().c_str());
        return;
    }

    history_.Visit(path.wstring());
    fileList_.Load(path);
    UpdateButtons();
    UpdateStatusBar();
    SetFocus(fileList_.GetHandle());
}

void MainWindow::NavigateUp() {
    const auto& current = fileList_.GetCurrentPath();
    if (current.has_parent_path() && current != current.root_path()) {
        NavigateTo(current.parent_path());
    }
}

void MainWindow::NavigateBack() {
    if (history_.CanGoBack()) {
        fileList_.Load(history_.GoBack());
        UpdateButtons();
        UpdateStatusBar();
    }
}

void MainWindow::NavigateForward() {
    if (history_.CanGoForward()) {
        fileList_.Load(history_.GoForward());
        UpdateButtons();
        UpdateStatusBar();
    }
}

void MainWindow::RefreshCurrent() {
    fileList_.Load(fileList_.GetCurrentPath());
    UpdateButtons();
    UpdateStatusBar();
}

void MainWindow::OnCreate(HINSTANCE instance) {
    btnBack_ = CreateWindowW(
        L"BUTTON", L"<", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(kIdBtnBack), instance, nullptr
    );

    btnForward_ = CreateWindowW(
        L"BUTTON", L">", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(kIdBtnForward), instance, nullptr
    );

    btnUp_ = CreateWindowW(
        L"BUTTON", L"^", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(kIdBtnUp), instance, nullptr
    );

    btnRefresh_ = CreateWindowW(
        L"BUTTON", L"R", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(kIdBtnRefresh), instance, nullptr
    );

    driveBox_ = CreateWindowW(
        L"COMBOBOX", L"", WS_CHILD | WS_VISIBLE | CBS_DROPDOWNLIST,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(kIdDriveBox), instance, nullptr
    );
    RefreshDriveList();

    addressBar_ = CreateWindowExW(
        WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(kIdAddressBar), instance, nullptr
    );
    SetWindowLongPtrW(addressBar_, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
    oldAddressProc_ = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(addressBar_, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(AddressBarProc))
    );

    statusBar_ = CreateWindowExW(
        0, STATUSCLASSNAMEW, nullptr, WS_CHILD | WS_VISIBLE | SBARS_SIZEGRIP,
        0, 0, 0, 0, hwnd_, reinterpret_cast<HMENU>(kIdStatusBar), instance, nullptr
    );

    fileList_.Create(hwnd_, instance, addressBar_);
    ApplyUiFont();

    const auto startDir = std::filesystem::current_path();
    history_.Initialize(startDir.wstring());
    fileList_.Load(startDir);
    UpdateButtons();
    UpdateStatusBar();
}

void MainWindow::OnSize(int width, int height) {
    SendMessageW(statusBar_, WM_SIZE, 0, 0);
    std::array<int, 2> parts{150, -1};
    SendMessageW(statusBar_, SB_SETPARTS, static_cast<WPARAM>(parts.size()), reinterpret_cast<LPARAM>(parts.data()));

    RECT rcStatus{};
    GetWindowRect(statusBar_, &rcStatus);
    const int statusH = rcStatus.bottom - rcStatus.top;

    constexpr int topBarH = 28;
    constexpr int padding = 4;
    constexpr int btnW = 30;
    constexpr int driveW = 64;

    int x = padding;
    for (HWND btn : {btnBack_, btnForward_, btnUp_, btnRefresh_}) {
        if (btn != nullptr) {
            MoveWindow(btn, x, padding, btnW, topBarH, TRUE);
        }
        x += btnW + padding;
    }

    if (driveBox_ != nullptr) {
        MoveWindow(driveBox_, x, padding, driveW, 220, TRUE);
    }
    x += driveW + padding;

    if (addressBar_ != nullptr) {
        MoveWindow(addressBar_, x, padding, width - x - padding, topBarH, TRUE);
    }

    const int listTop = topBarH + (padding * 2);
    fileList_.Resize(0, listTop, width, height - statusH - listTop);
}

void MainWindow::OnCommand(WPARAM wParam) {
    const auto id = static_cast<UINT_PTR>(LOWORD(wParam));

    if (id == kIdBtnBack) {
        NavigateBack();
    } else if (id == kIdBtnForward) {
        NavigateForward();
    } else if (id == kIdBtnUp) {
        NavigateUp();
    } else if (id == kIdBtnRefresh) {
        RefreshCurrent();
    } else if (id == kIdDriveBox && HIWORD(wParam) == CBN_SELCHANGE) {
        const auto index = static_cast<int>(SendMessageW(driveBox_, CB_GETCURSEL, 0, 0));
        if (index != CB_ERR) {
            std::array<wchar_t, 16> drive{};
            SendMessageW(driveBox_, CB_GETLBTEXT, static_cast<WPARAM>(index), reinterpret_cast<LPARAM>(drive.data()));
            NavigateTo(drive.data());
        }
    }
}

void MainWindow::OnNotify(LPARAM lParam) {
    const auto* lpnmh = reinterpret_cast<const NMHDR*>(lParam);
    if (lpnmh->hwndFrom != fileList_.GetHandle()) {
        return;
    }

    if (lpnmh->code == NM_DBLCLK) {
        const auto* item = reinterpret_cast<const NMITEMACTIVATE*>(lParam);
        if (item->iItem != -1) {
            const std::filesystem::path target = fileList_.GetTarget(item->iItem);
            std::error_code ec;
            if (std::filesystem::is_directory(target, ec)) {
                NavigateTo(target);
            } else {
                ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            }
        }
    } else if (lpnmh->code == LVN_KEYDOWN) {
        const auto* keyDown = reinterpret_cast<const NMLVKEYDOWN*>(lParam);
        if (keyDown->wVKey == VK_BACK) {
            NavigateUp();
        } else if (keyDown->wVKey == VK_F5) {
            RefreshCurrent();
        } else if (keyDown->wVKey == VK_RETURN) {
            const int selected = ListView_GetNextItem(fileList_.GetHandle(), -1, LVNI_SELECTED);
            if (selected != -1) {
                const std::filesystem::path target = fileList_.GetTarget(selected);
                std::error_code ec;
                if (std::filesystem::is_directory(target, ec)) {
                    NavigateTo(target);
                } else {
                    ShellExecuteW(nullptr, L"open", target.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
                }
            }
        }
    } else if (lpnmh->code == LVN_ITEMCHANGED) {
        const auto* changed = reinterpret_cast<const NMLISTVIEW*>(lParam);
        if ((changed->uChanged & LVIF_STATE) != 0 && (changed->uNewState & LVIS_SELECTED) != 0) {
            const std::filesystem::path target = fileList_.GetTarget(changed->iItem);
            UpdateStatusBar(target.filename().wstring());
        }
    } else if (lpnmh->code == NM_RCLICK) {
        fileList_.OnRightClick();
    }
}

LRESULT MainWindow::HandleMessage(UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE:
            OnCreate(reinterpret_cast<LPCREATESTRUCTW>(lParam)->hInstance);
            return 0;
        case WM_SIZE:
            OnSize(LOWORD(lParam), HIWORD(lParam));
            return 0;
        case WM_COMMAND:
            OnCommand(wParam);
            return 0;
        case WM_NOTIFY:
            OnNotify(lParam);
            return 0;
        case WM_DESTROY:
            if (uiFont_ != nullptr) {
                DeleteObject(uiFont_);
                uiFont_ = nullptr;
            }
            PostQuitMessage(0);
            return 0;
        default:
            return DefWindowProcW(hwnd_, msg, wParam, lParam);
    }
}

LRESULT CALLBACK MainWindow::StaticWindowProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    MainWindow* self = nullptr;

    if (msg == WM_NCCREATE) {
        const auto* createStruct = reinterpret_cast<const CREATESTRUCTW*>(lParam);
        self = static_cast<MainWindow*>(createStruct->lpCreateParams);
        self->hwnd_ = hwnd;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    } else {
        self = reinterpret_cast<MainWindow*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    }

    if (self != nullptr) {
        return self->HandleMessage(msg, wParam, lParam);
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int MainWindow::Run(HINSTANCE instance, int showCmd) {
    ComInitializer comGuard;

    const INITCOMMONCONTROLSEX icex{
        sizeof(INITCOMMONCONTROLSEX),
        ICC_LISTVIEW_CLASSES | ICC_BAR_CLASSES
    };
    InitCommonControlsEx(&icex);

    constexpr wchar_t kClassName[] = L"FileExploderClass";
    WNDCLASSW wc{};
    wc.lpfnWndProc = StaticWindowProc;
    wc.hInstance = instance;
    wc.lpszClassName = kClassName;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = reinterpret_cast<HBRUSH>(COLOR_WINDOW + 1);
    RegisterClassW(&wc);

    MainWindow window;
    const std::wstring title = std::format(L"File Exploder (ASM v{})", GetCoreVersion());

    HWND hwnd = CreateWindowExW(
        0,
        kClassName,
        title.c_str(),
        WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT, CW_USEDEFAULT,
        960, 640,
        nullptr,
        nullptr,
        instance,
        &window
    );

    if (hwnd == nullptr) {
        return 0;
    }

    ShowWindow(hwnd, showCmd);
    SetFocus(window.fileList_.GetHandle());

    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return static_cast<int>(msg.wParam);
}

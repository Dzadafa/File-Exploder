#include "ui/MainWindow.h"
#include <windows.h>

int WINAPI wWinMain(
    [[maybe_unused]] HINSTANCE hInstance,
    [[maybe_unused]] HINSTANCE hPrevInstance,
    [[maybe_unused]] PWSTR pCmdLine,
    int nCmdShow
) {
    return MainWindow::Run(hInstance, nCmdShow);
}

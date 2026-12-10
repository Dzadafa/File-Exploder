#pragma once

#include <string>
#include <string_view>
#include <vector>

class History {
public:
    void Initialize(std::wstring_view startPath);
    void Visit(std::wstring_view path);

    [[nodiscard]] std::wstring GoBack();
    [[nodiscard]] std::wstring GoForward();

    [[nodiscard]] bool CanGoBack() const noexcept { return !backStack_.empty(); }
    [[nodiscard]] bool CanGoForward() const noexcept { return !forwardStack_.empty(); }
    [[nodiscard]] const std::wstring& GetCurrent() const noexcept { return currentPath_; }

private:
    std::vector<std::wstring> backStack_;
    std::vector<std::wstring> forwardStack_;
    std::wstring currentPath_;
};

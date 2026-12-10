#include "History.h"
#include <utility>

void History::Initialize(std::wstring_view startPath) {
    currentPath_.assign(startPath);
    backStack_.clear();
    forwardStack_.clear();
}

void History::Visit(std::wstring_view path) {
    if (path == currentPath_) {
        return;
    }

    if (!currentPath_.empty()) {
        backStack_.push_back(std::move(currentPath_));
    }

    currentPath_.assign(path);
    forwardStack_.clear();
}

std::wstring History::GoBack() {
    if (backStack_.empty()) {
        return currentPath_;
    }

    forwardStack_.push_back(std::move(currentPath_));
    currentPath_ = std::move(backStack_.back());
    backStack_.pop_back();

    return currentPath_;
}

std::wstring History::GoForward() {
    if (forwardStack_.empty()) {
        return currentPath_;
    }

    backStack_.push_back(std::move(currentPath_));
    currentPath_ = std::move(forwardStack_.back());
    forwardStack_.pop_back();

    return currentPath_;
}

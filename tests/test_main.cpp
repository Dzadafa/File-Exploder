#include <gtest/gtest.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include "sys/FileSystem.h"
#include "sys/History.h"

extern "C" {
    long long GetCoreVersion();
    long long AsmComputeTotal(long long a, long long b);
}

TEST(HistoryTest, InitialState) {
    History history;
    history.Initialize(L"C:\\");

    EXPECT_EQ(history.GetCurrent(), L"C:\\");
    EXPECT_FALSE(history.CanGoBack());
    EXPECT_FALSE(history.CanGoForward());
    EXPECT_EQ(history.GoBack(), L"C:\\");
    EXPECT_EQ(history.GoForward(), L"C:\\");
}

TEST(HistoryTest, NavigationAndBranchClearing) {
    History history;
    history.Initialize(L"C:\\");

    history.Visit(L"C:\\Users");
    history.Visit(L"C:\\Users");
    EXPECT_EQ(history.GetCurrent(), L"C:\\Users");
    EXPECT_TRUE(history.CanGoBack());
    EXPECT_FALSE(history.CanGoForward());

    history.Visit(L"C:\\Windows");
    EXPECT_EQ(history.GetCurrent(), L"C:\\Windows");

    EXPECT_EQ(history.GoBack(), L"C:\\Users");
    EXPECT_TRUE(history.CanGoBack());
    EXPECT_TRUE(history.CanGoForward());

    EXPECT_EQ(history.GoForward(), L"C:\\Windows");
    EXPECT_FALSE(history.CanGoForward());

    EXPECT_EQ(history.GoBack(), L"C:\\Users");
    history.Visit(L"D:\\Projects");
    EXPECT_EQ(history.GetCurrent(), L"D:\\Projects");
    EXPECT_FALSE(history.CanGoForward());
    EXPECT_EQ(history.GoBack(), L"C:\\Users");
}

TEST(CoreAsmTest, VersionAndAddition) {
    EXPECT_EQ(GetCoreVersion(), 1337);
    EXPECT_EQ(AsmComputeTotal(40, 2), 42);
    EXPECT_EQ(AsmComputeTotal(-10, 25), 15);
    EXPECT_EQ(AsmComputeTotal(0, 0), 0);
}

TEST(FileSystemTest, GetDrivesReturnsAtLeastSystemDrive) {
    const auto drives = FileSystem::GetDrives();
    EXPECT_FALSE(drives.empty());
    const bool hasRootDrive = std::any_of(drives.begin(), drives.end(), [](const std::wstring& d) {
        return d.size() == 3 && d[1] == L':' && d[2] == L'\\';
    });
    EXPECT_TRUE(hasRootDrive);
}

TEST(FileSystemTest, ScanDirectoryDetectsFilesAndFolders) {
    namespace fs = std::filesystem;
    const fs::path tempDir = fs::temp_directory_path() / L"FileExploderUnitTest";
    std::error_code ec;
    fs::remove_all(tempDir, ec);
    fs::create_directories(tempDir / L"SubFolder");

    {
        std::ofstream outFile(tempDir / L"notes.txt");
        outFile << "automated test payload";
    }

    const auto entries = FileSystem::ScanDirectory(tempDir);
    ASSERT_EQ(entries.size(), 2u);

    const auto dirIt = std::find_if(entries.begin(), entries.end(), [](const FileEntry& e) {
        return e.name == L"SubFolder";
    });
    ASSERT_NE(dirIt, entries.end());
    EXPECT_TRUE(dirIt->isDirectory);

    const auto fileIt = std::find_if(entries.begin(), entries.end(), [](const FileEntry& e) {
        return e.name == L"notes.txt";
    });
    ASSERT_NE(fileIt, entries.end());
    EXPECT_FALSE(fileIt->isDirectory);

    fs::remove_all(tempDir, ec);
}

TEST(FileSystemTest, ScanNonExistentDirectoryReturnsEmpty) {
    const auto entries = FileSystem::ScanDirectory(L"Z:\\__NonExistent_Path_For_CI_Test__");
    EXPECT_TRUE(entries.empty());
}

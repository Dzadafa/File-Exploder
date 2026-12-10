cmake_minimum_required(VERSION 3.20)
project(FileExploder LANGUAGES C CXX ASM_NASM)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

add_compile_definitions(UNICODE _UNICODE)

if(WIN32)
    set(CMAKE_ASM_NASM_OBJECT_FORMAT win64)
endif()

include_directories(src)

set(CORE_SOURCES
    src/core.asm
    src/sys/FileSystem.cpp
    src/sys/History.cpp
)

set(GUI_SOURCES
    src/main.cpp
    src/ui/MainWindow.cpp
    src/ui/FileList.cpp
    ${CORE_SOURCES}
)

add_executable(${PROJECT_NAME} WIN32 ${GUI_SOURCES})

if(MINGW)
    target_link_options(${PROJECT_NAME} PRIVATE -municode)
endif()

target_link_libraries(${PROJECT_NAME} PRIVATE user32 kernel32 gdi32 shell32 comctl32 ole32 ntdll)

option(BUILD_TESTING "Build unit tests" ON)

if(BUILD_TESTING)
    enable_testing()
    include(FetchContent)
    FetchContent_Declare(
        googletest
        URL https://github.com/google/googletest/archive/refs/tags/v1.15.2.zip
    )
    set(gtest_force_shared_crt ON CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(googletest)

    add_executable(FileExploderTests
        tests/test_main.cpp
        ${CORE_SOURCES}
    )

    target_link_libraries(FileExploderTests PRIVATE
        GTest::gtest_main
        user32
        kernel32
        shell32
        ntdll
    )

    include(GoogleTest)
    gtest_discover_tests(FileExploderTests)
endif()

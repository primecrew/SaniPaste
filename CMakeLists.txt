cmake_minimum_required(VERSION 3.16)
project(SaniPaste VERSION 1.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

add_library(sanipaste_core STATIC
    src/unicode.cpp
    src/analyze.cpp
    src/config.cpp
)
target_include_directories(sanipaste_core PUBLIC src)

add_executable(sanipaste_tests tests/test_core.cpp)
target_link_libraries(sanipaste_tests PRIVATE sanipaste_core)

if(WIN32)
    enable_language(RC)
    add_executable(SaniPaste WIN32
        src/winmain.cpp
        src/app.rc
    )
    target_include_directories(SaniPaste PRIVATE src)
    target_link_libraries(SaniPaste PRIVATE sanipaste_core comctl32 shell32 user32 gdi32 advapi32)
    target_compile_definitions(SaniPaste PRIVATE
        UNICODE
        _UNICODE
        WIN32_LEAN_AND_MEAN
        NOMINMAX
        _WIN32_WINNT=0x0601
        NTDDI_VERSION=0x06010000
    )
    if(MINGW)
        target_link_options(SaniPaste PRIVATE -static -static-libgcc -static-libstdc++ -mwindows)
    endif()
    if(MSVC)
        target_compile_options(SaniPaste PRIVATE /utf-8 /W4)
        set_property(TARGET SaniPaste PROPERTY
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
endif()

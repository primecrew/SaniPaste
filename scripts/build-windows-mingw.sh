#!/bin/sh
# Cross-compile or natively compile SaniPaste.exe with MinGW-w64.
# From Linux: x86_64-w64-mingw32-g++ and x86_64-w64-mingw32-windres.
# From Windows, a MinGW shell can use g++ and windres instead.

set -eu
cd "$(dirname "$0")/.."

CXX=${CXX:-x86_64-w64-mingw32-g++}
WINDRES=${WINDRES:-x86_64-w64-mingw32-windres}

mkdir -p build-mingw dist
"$WINDRES" -I src -i src/app.rc -O coff -o build-mingw/app.res
"$CXX" -std=c++17 -O2 -s -Wall -Wextra \
    -DUNICODE -D_UNICODE -DWIN32_LEAN_AND_MEAN -DNOMINMAX \
    -D_WIN32_WINNT=0x0601 -DNTDDI_VERSION=0x06010000 \
    -Isrc \
    src/unicode.cpp src/analyze.cpp src/config.cpp src/winmain.cpp \
    build-mingw/app.res \
    -static -static-libgcc -static-libstdc++ -mwindows \
    -lcomctl32 -lshell32 -luser32 -lgdi32 -ladvapi32 \
    -o dist/SaniPaste.exe

echo "Built dist/SaniPaste.exe"

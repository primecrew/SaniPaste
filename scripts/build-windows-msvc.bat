@echo off
setlocal
cd /d "%~dp0.."
where cl >nul 2>&1
if errorlevel 1 (
  echo Open an x64 Native Tools Command Prompt for Visual Studio, then run this script.
  exit /b 1
)
if not exist build-msvc mkdir build-msvc
if not exist dist mkdir dist
rc /nologo /I src /fo build-msvc\app.res src\app.rc
if errorlevel 1 exit /b 1
cl /nologo /EHsc /std:c++17 /utf-8 /W4 /MT /O2 ^
  /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /D_WIN32_WINNT=0x0601 ^
  /Isrc ^
  src\unicode.cpp src\analyze.cpp src\config.cpp src\winmain.cpp build-msvc\app.res ^
  /Fe:dist\SaniPaste.exe ^
  /link /SUBSYSTEM:WINDOWS comctl32.lib shell32.lib user32.lib gdi32.lib advapi32.lib
if errorlevel 1 exit /b 1
echo Built dist\SaniPaste.exe

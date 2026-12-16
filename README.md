# SaniPaste

SaniPaste is a portable Windows notification-area program from PrimeCrew Software. It checks clipboard text when you ask, and it can put a cleaned copy back on the clipboard. It does not watch the clipboard, and it does not write the registry.

## Run

Put `SaniPaste.exe` in any folder and start it. The first run creates `sanipaste.ini` beside the program. There is no splash screen. A second copy reports that SaniPaste is already running.

- Left-click the tray icon, or choose **Check clipboard**, to check the plain text currently on the clipboard.
- When something is found, a window shows that text and highlights the problems. **Copy cleaned text** puts a cleaned copy on the clipboard. Nothing changes until you press it. The window keeps showing the original, and **Restore original** puts that plain text back.
- When nothing is found, SaniPaste says so.

Right-click the icon for Settings, the whitelist file, Help, About, and Exit. Help opens `docs\index.html` next to the program.

HTML and RTF on the clipboard are left out of the check. Only the plain text is read. A clean that actually changes the text replaces the clipboard with plain text. A clean that would not change the text leaves the clipboard, including any rich formatting, as it is.

## What a check looks for

- Invisible and zero-width characters, such as U+200B (zero-width space), U+200D (zero-width joiner), and U+FEFF. Cleaning removes them.
- Unusual spaces, such as U+00A0 (non-breaking space) and the other fixed-width and narrow no-break spaces. Cleaning turns them into a normal space.
- Typographic punctuation: curly quotes, the en dash, the em dash, the ellipsis, and a few related dashes. Em dashes are included. They become plain ASCII only when you choose that.
- Leftover markdown, such as `**bold**`, `# headings`, and list markers. The words stay. The markers are removed only when you choose that.

The two choices start from `sanipaste.ini`. You can change them for one clean in the check window without saving. **Settings** writes the defaults. Cleaning always removes invisible characters and normalizes unusual spaces, whether or not those boxes are checked.

A check stops at 2,000,000 characters.

## Whitelist and settings

`sanipaste.ini`, next to the exe, is the only settings file. `[Whitelist]` starts empty. The examples are comments until you remove the semicolon. One entry per line:

- the character itself
- a Unicode code, such as `U+2014` (`0x2014` and `\u2014` also work)
- a Windows Alt code: four digits with a leading zero, such as `0149` (bullet), `0151` (em dash), or `0152` (small tilde). `Alt+0151` is the same as `0151`

A whitelisted character is not flagged and is not changed by cleaning.

## Build

The program is C++17 and Win32. It targets Windows 7 and later. `dist/SaniPaste.exe` in this repository is a 64-bit build produced with MinGW-w64.

### Core tests

```
g++ -std=c++17 -Wall -Wextra -Isrc src/unicode.cpp src/analyze.cpp src/config.cpp tests/test_core.cpp -o sanipaste_tests
./sanipaste_tests
```

CMake builds the same tests, and on Windows it also builds `SaniPaste`:

```
cmake -S . -B build
cmake --build build
```

### Windows exe, MinGW-w64

On Linux, install `g++-mingw-w64-x86-64` (which provides `x86_64-w64-mingw32-g++` and `x86_64-w64-mingw32-windres`). Then:

```
./scripts/build-windows-mingw.sh
```

The script writes `dist/SaniPaste.exe` and links libgcc and libstdc++ statically, so those DLLs do not need to sit beside the program.

### Windows exe, Visual Studio

From an x64 Native Tools prompt:

```
scripts\build-windows-msvc.bat
```

The icon source is `src/sanipaste.ico`. `tools/make_icon.py` regenerates it.

## Package

`scripts/build-release.sh` rebuilds the exe, then writes three unsigned files into `dist/`:

- `SaniPaste-v1.0.0-setup.exe`, an NSIS installer. The default is a per-user install to `%LOCALAPPDATA%\Programs\SaniPaste`, with no administrator rights. The Start Menu shortcut is in the PrimeCrew Software group. The desktop shortcut is optional and off unless you tick it. Add/Remove Programs lists the app, and uninstall keeps `sanipaste.ini`.
- `SaniPaste-v1.0.0-win64.zip`, the portable copy. `SaniPaste.exe`, `README.md`, and `docs\` are at the top of the zip.
- `SaniPaste-v1.0.0-SHA256SUMS.txt`

Both copies keep `sanipaste.ini` next to the exe. On Linux the script needs `makensis` (`apt install nsis`) as well as the MinGW tools. Nothing in the script publishes a release.

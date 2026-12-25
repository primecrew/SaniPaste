# SaniPaste

**SaniPaste** is a free, open-source Windows **clipboard cleaner and text sanitizer** (system tray / notification-area app) from **PrimeCrew Software**. It checks the plain text on the clipboard when you ask, and it can put a cleaned copy back. It looks for hidden and zero-width Unicode characters, unusual and non-breaking spaces, typographic punctuation (smart quotes, em dashes, ellipses), leftover markdown, and common LLM or web-page paste artifacts, plus editable Outlook-style custom auto-replace rules for arrows and math symbols. It does not watch the clipboard, and it does not write the registry.

**Requirements:** Windows 7 or later (64-bit). No extra runtime.

**Install:** run the installer (`SaniPaste-v1.1.0-setup.exe`) or unzip the portable package and run `SaniPaste.exe` from a folder you can write to. Both copies keep `sanipaste.ini` next to the exe.

**User guide:** [docs/README.md](docs/README.md) is the step-by-step guide. In the app, right-click the tray icon and choose **Help** to open the offline copy in `docs\index.html`.

The screenshots below were taken in a Wine test environment on Linux, not on a real Windows PC. They show the program's own windows, wording, and highlight colors.

## Screenshots

The check window lists what it found and highlights the text. Nothing changes until you copy a cleaned version.

![The SaniPaste check window in the light theme, listing an arrow, a multiplication sign, and a less-than-or-equal sign as custom replacements, with those places highlighted in teal.](docs/images/check-window-light.png)

![The same check window in the dark theme. The background and text are dark, and the highlight colors stay readable.](docs/images/check-window-dark.png)

Settings stores the cleaning defaults, the theme, and the Replace and With table in `sanipaste.ini`.

![The SaniPaste Settings window in the light theme, showing the custom replacement table.](docs/images/settings-light.png)

![The SaniPaste Settings window in the dark theme, showing the same table.](docs/images/settings-dark.png)

Right-click the tray icon for Check clipboard, Settings, the whitelist file, Help, About, and Exit.

![The SaniPaste tray menu in the light theme.](docs/images/tray-menu-light.png)

![The tray menu with the app theme set to Dark. In this Wine test environment the menu stayed light.](docs/images/tray-menu-dark.png)

The offline guide follows the browser color scheme.

![The SaniPaste user guide in a light browser.](docs/images/guide-light.png)

![The SaniPaste user guide in a dark browser.](docs/images/guide-dark.png)

## Download

Get the latest release from [GitHub Releases](https://github.com/primecrew/SaniPaste/releases):

- `SaniPaste-v1.1.0-setup.exe` — installer. **Just for me** is the default, needs no administrator rights, and installs to `%LOCALAPPDATA%\Programs\SaniPaste`. The Start Menu shortcut is in the **PrimeCrew Software** group. A desktop shortcut is optional.
- `SaniPaste-v1.1.0-win64.zip` — portable copy. Unzip it and run `SaniPaste.exe`.
- `SaniPaste-v1.1.0-SHA256SUMS.txt` — SHA256 hashes of the setup, the zip, and `SaniPaste.exe`.

The builds are unsigned.

### Verify SHA256

In PowerShell, in the download folder:

```
Get-FileHash .\SaniPaste-v1.1.0-setup.exe -Algorithm SHA256
Get-FileHash .\SaniPaste-v1.1.0-win64.zip -Algorithm SHA256
Get-Content .\SaniPaste-v1.1.0-SHA256SUMS.txt
```

The hash must match the line for that file. Letter case does not matter. If it does not match, delete the download and get it again from the release page.

### SmartScreen

Because the files are unsigned, Windows SmartScreen may say **Windows protected your PC**. Check the SHA256 hash first. If it matches, **More info** then **Run anyway** starts the program. The same warning can appear for the portable `SaniPaste.exe`.

## Quick start

1. Install SaniPaste, or unzip the portable package, and start `SaniPaste.exe`.
2. Copy the text you want to check.
3. Left-click the tray icon, or right-click and choose **Check clipboard**.
4. If something is found, read the highlights. Tick **Also replace typographic punctuation** or **Also strip leftover markdown** if you want those changes. **Also apply custom replacements** starts on. Then **Copy cleaned text**.
5. Paste the cleaned text. **Restore original** puts the plain text from the check back on the clipboard.

Cleaning always removes invisible characters and turns unusual spaces into normal spaces. A clean that changes the text replaces the clipboard with plain text, so HTML and RTF formatting are not kept. A check stops at 2,000,000 characters.

The replacement table, the whitelist, the ini keys, and the known limits are in the [user guide](docs/README.md).

## Build

The program is C++17 and Win32. `dist/SaniPaste.exe` in this repository is a 64-bit build produced with MinGW-w64.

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

The script writes `dist/SaniPaste.exe` and links libgcc and libstdc++ statically.

### Windows exe, Visual Studio

From an x64 Native Tools prompt:

```
scripts\build-windows-msvc.bat
```

The icon source is `src/sanipaste.ico`. `tools/make_icon.py` regenerates it.

The offline guide is built from the Markdown in `docs/`:

```
python3 scripts/docs_to_html.py docs /tmp/sanipaste-guide
```

The screenshots must already be in `docs/images/`. `scripts/build-release.sh` renders the guide and also copies the HTML pages into `docs/`, so a checkout can open `docs/index.html`.

## Package

`scripts/build-release.sh` rebuilds the exe, renders the guide, then writes three unsigned files into `dist/`:

- `SaniPaste-v1.1.0-setup.exe`
- `SaniPaste-v1.1.0-win64.zip` — `SaniPaste.exe`, `README.md`, `LICENSE`, `COPYRIGHT`, and `docs\` at the top of the zip
- `SaniPaste-v1.1.0-SHA256SUMS.txt`

Both copies keep `sanipaste.ini` next to the exe. On Linux the script needs `makensis` (`apt install nsis`) as well as the MinGW tools. Nothing in the script publishes a release.

## License

Copyright (C) 2026 PrimeCrew Software. Licensed under the GNU General Public License v3.0 or later. See [LICENSE](LICENSE) and [COPYRIGHT](COPYRIGHT).

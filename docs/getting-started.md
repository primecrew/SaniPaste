# Getting started

[Back to the guide](README.md)

## What you need

- Windows 7 or later, 64-bit. The release builds are 64-bit.
- No extra runtime. The MinGW build links its compiler libraries into `SaniPaste.exe`.

## Install or portable

Choose one.

- **Installer** (`SaniPaste-v1.1.0-setup.exe`). **Just for me** is the default and needs no administrator rights. It installs to `%LOCALAPPDATA%\Programs\SaniPaste`. **For everyone** installs to Program Files and asks for permission. The Start Menu shortcut goes in the **PrimeCrew Software** group. A desktop shortcut is optional and off unless you tick it. An update installs over the existing copy and keeps `sanipaste.ini`.
- **Portable zip** (`SaniPaste-v1.1.0-win64.zip`). Unzip it into a folder you can write to, for example `C:\Apps\SaniPaste`, and run `SaniPaste.exe`. `sanipaste.ini` is created next to the program.

Both copies keep `sanipaste.ini` next to `SaniPaste.exe`. Setup does not move settings to `%APPDATA%`. If you install for everyone, choose a folder that stays writable, because the program saves settings beside itself.

The release builds are unsigned. See [SmartScreen and SHA256](#smartscreen-and-sha256) before you run them.

## First run

Start `SaniPaste.exe`. There is no splash screen. The first run creates `sanipaste.ini` beside the program, with the typographic and markdown choices off, custom replacements on, the built-in arrow and math rules, the theme set to System, and an empty whitelist. The commented examples in that file do nothing until you remove the semicolon. An older settings file with no `[Replacements]` section uses those built-in rules until Settings saves the section.

A second copy reports that SaniPaste is already running.

SaniPaste sits in the notification area. On Windows 10 and 11 the icon may be in the overflow panel until you pin it.

## The tray icon and menu

- **Left-click** the tray icon, or right-click and choose **Check clipboard**, to check the plain text currently on the clipboard.
- **Right-click** for the menu:
  - **Check clipboard**
  - **Settings...**
  - **Edit whitelist file...**
  - **Help**
  - **About SaniPaste**
  - **Exit**

![The tray menu open beside the notification area. Check clipboard is first, then Settings, Edit whitelist file, Help, About SaniPaste, and Exit.](images/tray-menu-light.png)

**Help** opens this guide. **About SaniPaste** shows the version, the copyright, and that the program is licensed under the GNU GPL v3 or later. **Exit** removes the tray icon and closes the program.

When a check finds nothing, SaniPaste says so. When it finds something, the [check window](checking.md) opens. Nothing on the clipboard changes until you copy a cleaned version.

## Uninstalling

- **Installed copy:** use **Apps & features** or **Programs and Features**, or run `uninstall.exe` in the install folder. Uninstall removes the program, the guide, `LICENSE`, `COPYRIGHT`, and the shortcuts. It keeps `sanipaste.ini`. The **PrimeCrew Software** Start Menu folder is removed only when it is empty.
- **Portable copy:** choose **Exit**, then delete the folder. Delete `sanipaste.ini` too if you do not want to keep the settings.

Close SaniPaste before you uninstall or replace the program file.

## SmartScreen and SHA256

The setup program and `SaniPaste.exe` are not code-signed. Windows SmartScreen may say **Windows protected your PC**. That warning means Windows does not recognize the publisher signature. It is not, by itself, a report that the file is damaged.

Check the download before you run it:

1. Download `SaniPaste-v1.1.0-setup.exe` or `SaniPaste-v1.1.0-win64.zip`, and `SaniPaste-v1.1.0-SHA256SUMS.txt`, from the same release.
2. In PowerShell, in the download folder:

```
Get-FileHash .\SaniPaste-v1.1.0-setup.exe -Algorithm SHA256
Get-FileHash .\SaniPaste-v1.1.0-win64.zip -Algorithm SHA256
Get-Content .\SaniPaste-v1.1.0-SHA256SUMS.txt
```

3. The hash from `Get-FileHash` must match the line for that file in `SaniPaste-v1.1.0-SHA256SUMS.txt`. The comparison ignores letter case. If the hashes differ, delete the download and get it again from the release page.

On the SmartScreen window, **More info** shows the program name. **Run anyway** starts it. Do that only after the hash matches.

## Silent install

`SaniPaste-v1.1.0-setup.exe /S` installs for the current user. `/ALLUSERS` installs for everyone. `/DESKTOP` adds the desktop shortcut. `/D=C:\path` chooses the folder on a new install. `uninstall.exe /S` uninstalls.

Next: [Checking the clipboard](checking.md)

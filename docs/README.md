# SaniPaste user guide

SaniPaste is a Windows notification-area program from PrimeCrew Software. It checks the plain text on the clipboard when you ask, and it can put a cleaned copy back. It does not watch the clipboard, and it does not write the registry.

![The SaniPaste check window in the light theme. The list names an arrow, a multiplication sign, and a less-than-or-equal sign as custom replacements. The preview highlights them in teal.](images/check-window-light.png)

The screenshots in this guide were taken in a Wine test environment, not on a real Windows PC. The windows, wording, and highlight colors are the program's own.

## Contents

1. [Getting started](getting-started.md): install or portable, first run, the tray icon and menu, uninstalling, SmartScreen, and checking SHA256
2. [Checking the clipboard](checking.md): how a check works, every category it flags, highlight colors, and examples
3. [Cleaning and Restore original](cleaning.md): what cleaning always does, the optional cleans, and putting the original text back
4. [Custom replacements](replacements.md): the Replace and With table, the built-in arrows and math symbols, and the `[Replacements]` section
5. [Settings and sanipaste.ini](settings.md): the Settings window, the theme, and every key in the settings file
6. [Whitelist](whitelist.md): the three ways to name a character, with examples
7. [Troubleshooting and FAQ](troubleshooting.md): known limits, common problems, and short answers

## Opening this guide from the app

Right-click the tray icon and choose **Help**. That opens `docs\index.html` next to the program. The installer and the portable zip both include this guide, so it works offline.

![The SaniPaste tray menu, with Check clipboard, Settings, Edit whitelist file, Help, About SaniPaste, and Exit.](images/tray-menu-light.png)

Under Wine, the tray menu stayed light even when the app theme was Dark. On Windows the menu follows the theme only when the system menu support is available.

![The same tray menu after the app was set to Dark, still light in the Wine test environment.](images/tray-menu-dark.png)

The guide follows the browser color scheme. Tables, code, and the highlight swatches stay readable in both.

Next: [Getting started](getting-started.md)

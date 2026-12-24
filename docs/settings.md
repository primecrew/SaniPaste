# Settings and sanipaste.ini

[Back to the guide](README.md)

## The Settings window

Right-click the tray icon and choose **Settings...**.

![The light Settings window, with the cleaning defaults, the Theme list, and the Replace and With table.](images/settings-light.png)

![The same Settings window in the dark theme.](images/settings-dark.png)

- **Replace typographic punctuation with plain ASCII** is the default for that box in the check window.
- **Strip leftover markdown** is the default for that box in the check window.
- **Apply custom replacements (arrows, math, auto-correct)** is the default for that box in the check window. It starts on.
- The **Replace** and **With** table, with **Add / Update**, **Remove**, and **Restore defaults**, edits the custom rules. See [Custom replacements](replacements.md).
- **Theme** is **System**, **Light**, or **Dark**. **Save** writes the choice and applies it.
- The path under **Settings file** is `sanipaste.ini` next to the program.
- **Edit whitelist...** opens that file.
- **Close** closes the window. Unsaved changes in the window are not written.

A single clean can still use a different choice in the check window without saving.

## Theme

| Value | What it does |
|-------|----------------|
| System | Follows the Windows app theme. This is the default. |
| Light | Keeps the light look even if Windows changes. |
| Dark | Keeps the dark look even if Windows changes. |

**System** reads the Windows app theme. SaniPaste reads that setting and does not write the registry. If the Windows setting is missing, SaniPaste uses the light look.

The check window, the Settings window, and the preview follow the theme. Title bars are darkened where Windows allows it. The tray menu, message boxes, and the installer follow Windows, and some controls keep the Windows control look. Highlight colors stay the same in both themes so the marked text remains readable.

The HTML guide follows the browser or Windows color scheme. It does not read `Theme` from `sanipaste.ini`.

## Where the file is

`sanipaste.ini` sits next to `SaniPaste.exe`, in a portable folder and in an installed folder. SaniPaste reads it when you check the clipboard or open Settings. It does not use the registry for its own settings.

The file is UTF-8 with a BOM, with Windows line endings. Lines that start with `;` or `#` are comments. **Settings** updates the keys below and the `[Replacements]` rules, and leaves comments and the whitelist as they are.

## Every key

### [Settings]

| Key | Values | Default | Meaning |
|-----|--------|---------|---------|
| `ReplaceTypographic` | `1` or `0`. Also `true`/`false`, `yes`/`no`, `on`/`off`. | `0` | Default for replacing typographic punctuation on a clean. |
| `StripMarkdown` | `1` or `0`. Also `true`/`false`, `yes`/`no`, `on`/`off`. | `0` | Default for stripping leftover markdown on a clean. |
| `Theme` | `System`, `Light`, or `Dark`. Letter case does not matter. | `System` | Window theme. |
| `ApplyReplacements` | `1` or `0`. Also `true`/`false`, `yes`/`no`, `on`/`off`. | `1` | Default for applying custom replacements on a clean. |

An unknown key, an unknown section, or a value that is not accepted is skipped, and the check window lists a note. An invalid `Theme` stays at `System` and adds a note.

### [Replacements]

One `Replace=With` rule per line. See [Custom replacements](replacements.md) for the built-in table, quoting, codes, and what happens when the section is missing or empty. A bad line is skipped and reported. The rest of the file is still used.

### [Whitelist]

One entry per line. See [Whitelist](whitelist.md). The section starts empty. A bad line is skipped and reported. The rest of the file is still used.

## Example

```
[Settings]
ReplaceTypographic=0
StripMarkdown=0
Theme=System
ApplyReplacements=1

[Replacements]
→=->
×=x
teh=the

[Whitelist]
U+2014
0149
```

That whitelist keeps em dashes and bullets. Cleaning still removes other invisible characters and still normalizes other unusual spaces. With custom replacements on, `→` becomes `->`, `×` becomes `x`, and `teh` becomes `the`.

## Editing by hand

**Edit whitelist file...** opens `sanipaste.ini` in the program Windows uses for that file, or in Notepad. Save the file, then check the clipboard again. You do not need to restart SaniPaste.

If the folder is read-only, Save cannot write the file. Move the portable copy to a writable folder, or reinstall for just you in `%LOCALAPPDATA%\Programs\SaniPaste`.

Next: [Custom replacements](replacements.md)

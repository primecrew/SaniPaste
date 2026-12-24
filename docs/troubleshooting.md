# Troubleshooting and FAQ

[Back to the guide](README.md)

## Known limits

- **Plain text only.** A check reads the plain text on the clipboard. HTML and RTF are ignored.
- **Cleaning drops HTML and RTF.** A clean that changes the text replaces the clipboard with plain text. **Restore original** puts the original plain text back, not the rich formatting.
- **2,000,000-character limit.** Longer clipboard text is not checked.
- **ZWJ and emoji.** U+200D, the zero-width joiner, is flagged and removed. Some emoji are sequences joined with U+200D, such as a family or a profession. Cleaning those sequences can split them into separate emoji. Variation selectors used by ordinary emoji are left alone. If you need to keep a joiner, put U+200D on the [whitelist](whitelist.md).
- **Alt codes need a leading zero.** Write `0151`, not `151`. `Alt+0151` is accepted. See [Whitelist](whitelist.md#a-windows-alt-code).
- **Markdown false positives.** A line that starts with `- ` or `* ` is treated as a list, even when it is an ordinary sentence. `---` on its own line is treated as a horizontal rule. `__init__` is not treated as bold. If a false positive is in the way, leave **Strip leftover markdown** off for that clean.
- **⇐ and ≤ both become `<=`.** That is the built-in table. Change one rule if you need them to stay different. See [Custom replacements](replacements.md#shared-replacements).
- **Custom replacements inside a code fence.** A fenced block still has its arrows and math symbols flagged and replaced. Only the markdown scan skips the inside of a fence.
- **A missing `[Replacements]` section is not the same as an empty one.** A version 1.0.0 settings file has no section, so SaniPaste uses the built-in rules until Settings saves them. An empty section means no rules, and the built-in table does not come back on the next start.

## The tray icon is missing

On Windows 10 and 11, open the overflow panel on the notification area and drag the SaniPaste icon onto the taskbar. If SaniPaste is not running, start `SaniPaste.exe` again. A second start says it is already running.

## Help says the guide was not found

**Help** opens `docs\index.html` in the same folder as `SaniPaste.exe`. The installer and the portable zip include that folder. If you copied only the exe, copy `docs` next to it as well, or run the installer or unzip the portable package again.

## SmartScreen blocked the download

The release is unsigned. Check the SHA256 hash, then use **More info** and **Run anyway** if the hash matches. See [SmartScreen and SHA256](getting-started.md#smartscreen-and-sha256).

## The hash does not match

Delete the file and download it again from the same release as `SaniPaste-v1.1.0-SHA256SUMS.txt`. Compare the whole hash. A partial download will not match.

## Settings will not save

`sanipaste.ini` is written next to the exe. The folder has to be writable. A portable copy in a read-only folder cannot save. The per-user install folder, `%LOCALAPPDATA%\Programs\SaniPaste`, is writable for the user who installed it.

## A whitelist line was ignored

The check window lists notes from `sanipaste.ini`. Common causes: `151` without the leading zero, two entries on one line, or a code that is not valid. See [Whitelist](whitelist.md).

## A replacement line was ignored

The check window lists the line number. Common causes: no `=` on the line, an empty Replace side, or a code such as `U+ZZ`. A second rule with the same Replace text is skipped, and the first rule stays. See [Custom replacements](replacements.md#sanipasteini).

## The check found markdown I did not mean

Leave **Also strip leftover markdown** off, and copy the cleaned text only if you also want invisible characters and unusual spaces fixed. The words are not changed unless that box is on. See [Known limits](#known-limits).

## An emoji broke after cleaning

Cleaning removes U+200D. Whitelist U+200D if you need those sequences kept, then check again. Variation selectors are not removed.

## The clipboard lost its formatting

That happens when a clean changes the text. SaniPaste writes plain text back. **Restore original** restores the plain text from the check, not the earlier HTML or RTF. Copy the original from the source again if you need the formatting.

## The window is light, or dark, when I expected the other

Open **Settings** and look at **Theme**. **System** follows the Windows app theme. **Light** and **Dark** keep that choice. The guide follows the browser color scheme, which can differ from the app theme.

## Does SaniPaste watch the clipboard?

No. It checks when you left-click the tray icon or choose **Check clipboard**.

## Does it write the registry?

The program does not write the registry. The installer writes the Add/Remove Programs entry and the shortcuts. **System** theme reads the Windows app-theme value and does not change it.

## Where is sanipaste.ini?

Next to `SaniPaste.exe`, for both the installer and the portable zip. Settings shows the full path.

## Does uninstalling remove my settings?

The uninstaller keeps `sanipaste.ini`. Delete that file yourself if you want it gone. A portable copy is removed by deleting its folder.

## Can I run it from a USB stick?

Yes, if the folder is writable. Use the portable zip. The first run creates `sanipaste.ini` beside the exe.

## FAQ

**What is cleaned even when the optional boxes are off?** Invisible characters are removed, line and paragraph separators become newlines, and unusual spaces become normal spaces. Custom replacements are on by default. Turn **Also apply custom replacements** off to leave those matches unchanged.

**Do I have to clean every finding?** No. Close the window to leave the clipboard unchanged.

**Can I change the cleaning boxes without saving?** Yes. The boxes in the check window apply to that clean. Settings stores the defaults.

**Why is a normal hyphen not flagged?** Only the typographic dashes and the non-breaking hyphen are in that category. A plain `-` is left alone, except when it is part of markdown such as a list marker or a horizontal rule.

**Why was `>=` not treated as a quote?** A blockquote needs `>` followed by a space, or `>` at the end of the line. `>=` and `>5` are not quotes.

**Is there a 32-bit build?** The release packages are 64-bit.

See also [Custom replacements](replacements.md).

Back to [Getting started](getting-started.md).

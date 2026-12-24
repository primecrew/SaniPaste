# Custom replacements

[Back to the guide](README.md)

SaniPaste can replace text you choose, such as an arrow or a math symbol, when you copy a cleaned clipboard. The rules live in `sanipaste.ini` and in the Settings window. A check never changes the clipboard by itself. The same on-demand path still applies: check, preview, then **Copy cleaned text**.

![The light Settings window, with Apply custom replacements checked and the Replace and With table showing the built-in arrows and math symbols.](images/settings-light.png)

![The same Settings window in the dark theme.](images/settings-dark.png)

## What the first run includes

A new `sanipaste.ini` turns custom replacements on and writes these rules. You can edit, remove, or add to them.

| Replace | Code | With |
|---------|------|------|
| → | U+2192 | `->` |
| ← | U+2190 | `<-` |
| ↔ | U+2194 | `<->` |
| ⇒ | U+21D2 | `=>` |
| ⇐ | U+21D0 | `<=` |
| ⇔ | U+21D4 | `<=>` |
| × | U+00D7 | `x` |
| ÷ | U+00F7 | `/` |
| ≠ | U+2260 | `!=` |
| ≤ | U+2264 | `<=` |
| ≥ | U+2265 | `>=` |
| ± | U+00B1 | `+/-` |

Curly quotes, dashes, and the ellipsis stay with **Replace typographic punctuation**. They are not in this table. The bullet U+2022 and the small tilde U+02DC are not included either. Those two are the whitelist examples in `sanipaste.ini`.

### Shared replacements

⇐ (U+21D0) and ≤ (U+2264) both become `<=`. After a clean, the two symbols look the same. If you need to tell them apart, change one of the rules, or turn custom replacements off for that clean.

`=>` and `<=>` contain `=`. SaniPaste writes those With values in quotes, for example `⇒="=>"`, so the line stays one rule.

## Settings

Right-click the tray icon and choose **Settings...**.

- **Apply custom replacements (arrows, math, auto-correct)** is the default for the matching box in the check window. It starts on.
- The **Replace** and **With** table lists the current rules. Select a row to load it into the boxes.
- Type a **Replace** value and a **With** value, then **Add / Update**. If that Replace text is already in the list, the With value is updated. Otherwise the rule is added.
- **Remove** deletes the selected rule in the window.
- **Restore defaults** puts the built-in table back in the window.
- **Save** writes the table and the other settings to `sanipaste.ini`. Until you save, the window changes are not stored.
- **Edit whitelist...** still opens `sanipaste.ini`.

In the Replace box, a code such as `U+2192` means that character. Ordinary text, including a word such as `teh`, is stored as typed. Leave With empty to delete the matched text.

A single clean can use a different choice in the check window without saving.

## The check window

When a rule matches, the list names it, for example:

`Position 4: Custom replacement: → (U+2192) -> "->"`

The preview highlights that span in teal. The text on the highlight is dark, in both the light theme and the dark theme.

![The light check window. An arrow, a multiplication sign, and a less-than-or-equal sign are listed as custom replacements and highlighted in teal.](images/check-window-light.png)

![The same check in the dark theme.](images/check-window-dark.png)

**Also apply custom replacements** starts from Settings. You can change it for one clean without saving. If the box is off, the matches stay in the list and the copied text keeps those characters, the same way the other optional cleans leave their findings unchanged.

## How a clean applies the rules

Cleaning walks the original text once, from left to right.

- At each place, the longest matching Replace text wins. If two rules are the same length, the earlier rule wins.
- The With text is inserted as written. It is not scanned again, so a rule cannot keep replacing its own output.
- A match is skipped when any character in that span is on the [whitelist](whitelist.md). The character is not flagged and not replaced. A shorter rule may still match the rest.
- Custom replacements run before the typographic clean. If both could change the same character, the custom rule wins when **Also apply custom replacements** is on.
- The With text is not cleaned again. If you want a no-break space turned into a normal space, do not put a no-break space in With.
- Lines inside a fenced code block are still checked and replaced. Custom replacements are character substitutions, like invisible characters and typographic punctuation. Only the markdown scan skips the inside of a fence. A markdown strip still leaves the lines inside the fence, after any replacements.

**Restore original** still puts back the plain text from the check.

## sanipaste.ini

The file stays next to `SaniPaste.exe`. It is UTF-8 with a BOM and Windows line endings.

### ApplyReplacements

In `[Settings]`:

```
ApplyReplacements=1
```

`1` is the default. The same values as the other switches work: `1`/`0`, `true`/`false`, `yes`/`no`, `on`/`off`. Letter case does not matter.

### [Replacements]

One rule per line: `Replace=With`.

```
[Replacements]
→=->
U+2192=->
0x00D7=x
\u2260=!=
0151=-
teh=the
gone=
" "="_"
x=" a "
⇒="=>"
```

- The first `=` splits the line. A later `=` belongs to the With text. Quote the Replace side if it contains `=`.
- The left side may be the characters themselves, or one code: `U+2192`, `0x2192`, `\u2192`, or a Windows Alt code with a leading zero, such as `0151`. Several codes separated by spaces are joined, so `U+2192 U+2192` is two arrows.
- `151` without a leading zero is the three characters `151`, not an Alt code.
- Codes are read on the left side only. On the right side, `U+2192` is those characters, not an arrow.
- An unquoted side is trimmed. Quote a side to keep leading or trailing spaces. A quoted value can contain `=`.
- An empty With, or `""`, deletes the match.
- A line that starts with `;` or `#` is a comment. A comment has to be the whole line.
- A bad line is skipped and reported in the check window. The other rules are still used.
- The same Replace text twice keeps the first rule and reports the later line.
- Replace can be up to 64 characters. With can be up to 256. The file uses the first 200 rules.

**Save** in Settings rewrites the rule lines from the table. Comments and blank lines in the section stay. The whitelist and the other comments stay.

## Upgrade, and an empty table

These two cases are different.

- If `[Replacements]` is missing, SaniPaste uses the built-in arrows and math symbols. That is what happens on a first run of an older `sanipaste.ini` from version 1.0.0, which has no such section. Settings shows the built-in table and says that Save will write it. The file is not rewritten until you save.
- If `[Replacements]` is present, SaniPaste uses only the rules written there. An empty section, including a section that contains only comments, means no custom rules. Deleting every rule and saving writes that empty section, so the next start does not put the built-in rules back.

**Restore defaults**, then **Save**, writes the built-in table again.

Next: [Whitelist](whitelist.md)

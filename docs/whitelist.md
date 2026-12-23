# Whitelist

[Back to the guide](README.md)

Characters on the whitelist are left alone. They are not flagged, and cleaning does not change them. The whitelist starts empty.

Open the file with **Edit whitelist file...** on the tray menu, or **Edit whitelist...** in Settings. Put one entry on each line under `[Whitelist]`. A line that starts with `;` or `#` is a comment.

## Three ways to name a character

### The character itself

Type the character, or paste it. Save the file as UTF-8 if the character is not on the keyboard.

```
—
•
```

A quoted single character, such as `'-'` or `"-"`, also works.

### A Unicode code

`U+2014` is an em dash. `0x2014` and `\u2014` are the same character. Letter case does not matter.

```
U+2014
0x00A0
\u200B
```

### A Windows Alt code

A Windows Alt code is four digits with a leading zero. These are the Alt+0xxx codes from Windows-1252. They are not Unicode values.

| Entry | Character |
|-------|-----------|
| `0149` | bullet, U+2022 |
| `0151` | em dash, U+2014 |
| `0152` | small tilde, U+02DC |
| `0160` | S with caron, U+0160 |

`Alt+0151` is the same as `0151`.

`151` is rejected. The leading zero is required, so the entry cannot be confused with a different number. Codes run from `0000` to `0255`.

## What the whitelist does not do

- It does not turn cleaning off for other characters.
- It does not hide markdown that happens to sit next to a whitelisted character. `**` + an em dash + `**` can still be flagged as markdown if the dash is whitelisted. The dash itself is left unchanged.
- It does not accept a word, a range, or two characters on one line.

## Examples

Keep em dashes, and still flag other punctuation:

```
[Whitelist]
U+2014
```

Keep no-break spaces that you inserted on purpose:

```
[Whitelist]
U+00A0
```

Keep bullets typed with Alt+0149:

```
[Whitelist]
0149
```

The default file includes these as comments. Remove the semicolon to use one.

## If a line is rejected

The check window lists a note, for example that `151` needs a leading zero, or that a line is not a character, a Unicode code, or an Alt code. Fix the line and check again. Other valid lines are still used.

Next: [Troubleshooting and FAQ](troubleshooting.md)

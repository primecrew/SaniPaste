# Cleaning and Restore original

[Back to the guide](README.md)

## Nothing changes until you copy

The check window shows the original text. **Copy cleaned text** puts a cleaned copy on the clipboard. **Close** leaves the clipboard as it was.

A clean that actually changes the text replaces the clipboard with plain text. HTML and RTF formatting are not kept. A clean that would not change the text leaves the clipboard, including any rich formatting, as it is.

## What cleaning always does

Whether or not the optional boxes are checked, **Copy cleaned text**:

- removes invisible characters, except characters on the [whitelist](whitelist.md)
- turns U+2028 and U+2029 into a newline
- turns unusual spaces into a normal space

The status line says so: cleaning always removes invisible characters and turns unusual spaces into normal spaces.

## The optional cleans

**Also replace typographic punctuation** and **Also strip leftover markdown** start off, unless you change the defaults in [Settings](settings.md). **Also apply custom replacements** starts on, unless you turn that default off. Changing a box in the check window affects that clean only. It does not save the choice.

- **Also replace typographic punctuation with plain ASCII (quotes, dashes, ellipsis).** Curly quotes become straight quotes, the dashes and the non-breaking hyphen become `-`, and an ellipsis becomes three dots.
- **Also strip leftover markdown (`**bold**`, headings, lists).** Markers are removed and the words stay. Lines inside a fenced code block are kept. The fence lines themselves are removed.
- **Also apply custom replacements (e.g. → -> ->).** Each matching rule is replaced once, longest match first. See [Custom replacements](replacements.md). If the box is off, those findings stay in the copied text.

Custom replacements run on the original text, before the typographic clean. A character that has its own rule is changed by that rule when this box is on. Lines inside a fenced code block are replaced too. A markdown strip still keeps those lines.

Example, starting from text that contains a zero-width space, a no-break space, an em dash, `**bold**`, and an arrow:

| Choices | Result |
|---------|--------|
| Typographic and markdown off, replacements off | The zero-width space is gone and the no-break space is a normal space. The em dash, `**bold**`, and the arrow stay. |
| Replace punctuation on | The same, and the em dash becomes `-`. |
| Strip markdown on | The same as the first row, and `**bold**` becomes `bold`. |
| Custom replacements on | The same as the first row, and the arrow becomes `->`. |
| All three on | Invisible characters removed, spaces normalized, em dash replaced, markdown markers removed, arrow replaced. |

## Restore original

After a clean that changed the clipboard, **Restore original** is available. It puts the original plain text back on the clipboard. It does not put HTML or RTF back. If the original clipboard had rich formatting, that formatting is already gone once a clean has replaced the clipboard.

The check window keeps showing the text from the check. Restore does not re-run the check.

## After you paste

Paste into the other program after **Copy cleaned text**. If the result is not what you wanted, use **Restore original**, then check again. A whitelist change is read the next time you check or open Settings.

Next: [Custom replacements](replacements.md)

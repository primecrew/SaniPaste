# Checking the clipboard

[Back to the guide](README.md)

## How a check works

Copy the text you want to check, then left-click the tray icon or choose **Check clipboard**. SaniPaste reads the plain text on the clipboard. It does not watch the clipboard, and it does not change anything during the check.

HTML and RTF on the clipboard are left out. Only the plain-text copy is read. If the clipboard has no plain text, the check treats it as empty.

A check stops at 2,000,000 characters. Longer text is not checked.

Positions in the list start at 1 and count characters, not bytes. Click a row to select that place in the preview.

## The check window

![The light check window. Three custom replacements are listed, and the preview highlights an arrow, a multiplication sign, and a less-than-or-equal sign in teal.](images/check-window-light.png)

![The same check in the dark theme. The window background and text follow the dark colors, and the highlight colors stay readable.](images/check-window-dark.png)

The top of the window is the legend. The list names each finding. The preview shows the text, with invisible characters replaced by labels such as `[ZWSP]` and unusual spaces shown as a middle dot. Those labels are only for the preview. The cleaned text is made from the original clipboard text.

The three check boxes start from [Settings](settings.md). You can change them for one clean without saving.

## Highlight colors

The highlight colors are the same in the light theme and the dark theme. The text on a highlight is dark, so it stays readable on both.

<div>
<span class="swatch swatch-pink"></span> Pink: invisible or zero-width characters, and line or paragraph separators.
</div>
<div>
<span class="swatch swatch-amber"></span> Amber: unusual spaces.
</div>
<div>
<span class="swatch swatch-blue"></span> Blue: typographic punctuation.
</div>
<div>
<span class="swatch swatch-orange"></span> Orange: leftover markdown.
</div>
<div>
<span class="swatch swatch-teal"></span> Teal: a custom replacement, such as an arrow or a math symbol.
</div>

When a character sits inside a markdown span, the character color is painted on top, so the character stays visible. A custom replacement is painted after markdown and before the single-character colors, so a character that is also invisible or typographic keeps that color.

## Invisible characters

Cleaning removes these. The preview shows a short label, such as `[ZWSP]`, `[ZWJ]`, or `[BOM]`.

| Character | Name | Example of where it shows up |
|-----------|------|------------------------------|
| U+200B | Zero-width space | `Hello` + U+200B + `world` looks like `Helloworld` |
| U+200C | Zero-width non-joiner | pasted from a web page or a PDF |
| U+200D | Zero-width joiner | also used inside some emoji sequences; see [Known limits](troubleshooting.md#known-limits) |
| U+FEFF | Byte order mark | at the start of text copied from a UTF-8 file |
| U+00AD | Soft hyphen | a hyphen that appears only when a line breaks |
| U+200E, U+200F | Left-to-right and right-to-left marks | copied from mixed-direction text |
| U+202A to U+202E | Bidi embedding and override | can reorder how the following text is displayed |
| U+2066 to U+2069 | Bidi isolates | the newer form of the same kind of mark |
| U+2060 | Word joiner | an invisible glue between characters |
| U+2028, U+2029 | Line separator and paragraph separator | look like a line break; cleaning turns each one into a newline |

Also flagged and removed: other control characters except tab, line feed, and carriage return; U+034F; U+061C; U+180E; U+2061 to U+2064; U+206A to U+206F; U+FFF9 to U+FFFB; U+E0001; and the tag characters U+E0020 to U+E007F.

Tab, ordinary line breaks, and the variation selectors U+FE00 to U+FE0F and U+E0100 to U+E01EF are left alone, so ordinary emoji are not flagged for those selectors.

## Unusual spaces

Cleaning turns each of these into a normal space. The preview shows a middle dot.

| Character | Name |
|-----------|------|
| U+00A0 | No-break space |
| U+1680 | Ogham space mark |
| U+2000 to U+200A | En quad through hair space, including figure space and thin space |
| U+202F | Narrow no-break space |
| U+205F | Medium mathematical space |
| U+3000 | Ideographic space |

Example: `10` + U+00A0 + `km` looks like `10 km`, but the space is not a normal space. After a clean it becomes `10 km` with U+0020.

## Typographic punctuation

These are flagged. They stay as they are unless you turn on [Replace typographic punctuation](cleaning.md#the-optional-cleans).

| Character | Name | ASCII replacement when that clean is on |
|-----------|------|------------------------------------------|
| U+2011 | Non-breaking hyphen | `-` |
| U+2012 | Figure dash | `-` |
| U+2013 | En dash | `-` |
| U+2014 | Em dash | `-` |
| U+2015 | Horizontal bar | `-` |
| U+2018, U+2019, U+201A, U+201B | Single quotation marks | `'` |
| U+201C, U+201D, U+201E, U+201F | Double quotation marks | `"` |
| U+2026 | Horizontal ellipsis | `...` |

Example: `She said ` + U+201C + `hello` + U+201D is flagged. With the optional clean off, the curly quotes stay. With it on, the cleaned text uses straight quotes.

## Leftover markdown

These are flagged. The words stay unless you turn on [Strip leftover markdown](cleaning.md#the-optional-cleans).

| What is flagged | Example | What a strip leaves |
|-----------------|---------|---------------------|
| Heading | `# Title` | `Title` |
| List marker | `- item`, `* item`, `+ item`, `1. item`, `1) item` | `item` |
| Blockquote | `> quoted text` | `quoted text` |
| Horizontal rule | `---`, `***`, `___` | the line is removed |
| Code fence | a line of three or more `` ` `` or `~` | the fence lines are removed; the lines between them are kept and not scanned |
| Bold | `**bold**`, `__bold text__` | `bold`, `bold text` |
| Italic | `*italic*` | `italic` |
| Strike | `~~old~~` | `old` |
| Code | `` `code` `` | `code` |
| Link | `[label](https://example.com)` | `label` |
| Image | `![alt](image.png)` | `alt` |

`__bold__` counts only when the text inside has a space, so `__init__` is not treated as markdown. A backslash before a marker, as in `\*not italic\*`, is not flagged.

A line that starts with `- ` or `* ` is treated as a list. That includes ordinary sentences such as `- see note`. See [Known limits](troubleshooting.md#known-limits).

## Custom replacements

A rule in `[Replacements]` is flagged when its Replace text appears. The list names the rule, for example `Custom replacement: → (U+2192) -> "->"`. The characters stay unless [custom replacements](replacements.md) are on for that clean.

The built-in rules are the arrows and math symbols on that page. Curly quotes, dashes, and the ellipsis stay in the typographic category above.

A match is not flagged when any character in it is on the whitelist. Matches inside a fenced code block are still flagged. Only the markdown scan skips the inside of a fence.

## Whitelist

A character on the [whitelist](whitelist.md) is not flagged and is not changed by cleaning. Markdown around a whitelisted character can still be flagged. A custom replacement that contains a whitelisted character is not flagged and is not replaced.

Next: [Cleaning and Restore original](cleaning.md)

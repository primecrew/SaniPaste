#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

// What a check reports. Rich HTML/RTF on the clipboard is not a finding:
// the program only analyzes plain text.

enum class IssueKind {
    Invisible,
    UnusualSpace,
    Typographic,
    Markdown,
    Replacement
};

// One Outlook-style rule. replace is the text to find. with is the text that
// replaces it when a clean applies custom replacements. An empty with deletes
// the matched text.
struct ReplacementRule {
    std::u32string replace;
    std::u32string with;
};

enum class CharClass {
    Normal,
    Invisible,      // removed when cleaning
    LineSeparator,  // U+2028 / U+2029 become a newline when cleaning
    UnusualSpace,   // becomes U+0020 when cleaning
    Typographic     // becomes ASCII only when that choice is on
};

struct Finding {
    size_t start = 0;  // inclusive code-point index
    size_t end = 0;    // exclusive
    IssueKind kind = IssueKind::Invisible;
    char32_t codepoint = 0;
    std::string name;
    std::u32string replace;
    std::u32string with;
};

struct Analysis {
    std::vector<Finding> findings;
};

struct CleanOptions {
    bool replace_typographic = false;
    bool strip_markdown = false;
    bool apply_replacements = false;
};

// The window refuses clipboard text longer than this. Positions are code points.
inline constexpr size_t kMaxCheckedCharacters = 2000000;

CharClass ClassifyChar(char32_t cp);
const char* CharacterName(char32_t cp);

// Empty when cp is not typographic punctuation.
std::u32string TypographicAscii(char32_t cp);

// Built-in arrows and math symbols. Curly quotes, dashes, and the ellipsis
// stay with ReplaceTypographic. Bullet and small tilde are not included.
std::vector<ReplacementRule> DefaultReplacements();

Analysis AnalyzeText(std::u32string_view text,
                     const std::vector<char32_t>& whitelist,
                     const std::vector<ReplacementRule>& replacements = {});

// Always removes invisible characters and maps unusual spaces to U+0020,
// except characters on the whitelist. Typographic punctuation, custom
// replacements, and markdown change only when the matching option is set.
// Whitelisted characters stay. Custom replacements are a single left-to-right
// pass, longest match first, and the inserted text is not scanned again.
std::u32string CleanText(std::u32string_view text,
                         CleanOptions options,
                         const std::vector<char32_t>& whitelist,
                         const std::vector<ReplacementRule>& replacements = {});

struct DisplayRange {
    size_t start = 0;  // UTF-16 code unit in DisplayText::text
    size_t end = 0;
    IssueKind kind = IssueKind::Invisible;
    size_t finding_index = 0;
};

struct DisplayText {
    std::u16string text;
    std::vector<DisplayRange> ranges;
};

// Invisible characters are replaced with visible labels such as [ZWSP].
// Unusual spaces are shown as a middle dot. The cleaned text is computed
// from the original, not from this preview.
DisplayText BuildDisplay(std::u32string_view text, const std::vector<Finding>& findings);

std::string DescribeFinding(const Finding& finding);

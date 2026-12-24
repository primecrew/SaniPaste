#include "analyze.h"

#include "unicode.h"

#include <algorithm>
#include <optional>
#include <utility>

namespace {

bool IsWordChar(char32_t c) {
    if (c < 128) {
        return (c >= U'0' && c <= U'9') || (c >= U'A' && c <= U'Z') || (c >= U'a' && c <= U'z') ||
               c == U'_';
    }
    if (c >= 0x00C0 && c <= 0x024F) {
        return true;
    }
    if (c >= 0x0370 && c <= 0x1FFF) {
        return true;
    }
    if (c >= 0x3040 && c <= 0x30FF) {
        return true;
    }
    if (c >= 0x3400 && c <= 0x9FFF) {
        return true;
    }
    if (c >= 0xAC00 && c <= 0xD7AF) {
        return true;
    }
    if (c >= 0xF900 && c <= 0xFAFF) {
        return true;
    }
    return false;
}

bool IsUnusualSpace(char32_t cp) {
    if (cp == 0x00A0 || cp == 0x1680 || cp == 0x202F || cp == 0x205F || cp == 0x3000) {
        return true;
    }
    // U+2000..U+200A are spaces. U+200B is a zero-width space, not in this range.
    return cp >= 0x2000 && cp <= 0x200A;
}

bool IsMdSpace(char32_t c) {
    return c == U' ' || c == U'\t' || IsUnusualSpace(c);
}

bool IsInvisibleChar(char32_t cp) {
    if (cp == 0x09 || cp == 0x0A || cp == 0x0D) {
        return false;
    }
    if (cp < 0x20 || cp == 0x7F || (cp >= 0x80 && cp <= 0x9F)) {
        return true;
    }
    switch (cp) {
        case 0x00AD:
        case 0x034F:
        case 0x061C:
        case 0x180E:
        case 0x200B:
        case 0x200C:
        case 0x200D:
        case 0x200E:
        case 0x200F:
        case 0x202A:
        case 0x202B:
        case 0x202C:
        case 0x202D:
        case 0x202E:
        case 0x2060:
        case 0x2061:
        case 0x2062:
        case 0x2063:
        case 0x2064:
        case 0x2066:
        case 0x2067:
        case 0x2068:
        case 0x2069:
        case 0x206A:
        case 0x206B:
        case 0x206C:
        case 0x206D:
        case 0x206E:
        case 0x206F:
        case 0xFEFF:
        case 0xFFF9:
        case 0xFFFA:
        case 0xFFFB:
        case 0xE0001:
            return true;
        default:
            break;
    }
    // Tag characters can hide text. Variation selectors (U+FE00..U+FE0F and
    // U+E0100..U+E01EF) are left alone so ordinary emoji are not flagged.
    return cp >= 0xE0020 && cp <= 0xE007F;
}

std::vector<char32_t> SortedWhitelist(const std::vector<char32_t>& in) {
    std::vector<char32_t> w = in;
    std::sort(w.begin(), w.end());
    w.erase(std::unique(w.begin(), w.end()), w.end());
    return w;
}

bool OnList(const std::vector<char32_t>& sorted, char32_t cp) {
    return std::binary_search(sorted.begin(), sorted.end(), cp);
}

struct PrefixMatch {
    size_t end = 0;
    const char* name = "";
};

std::optional<PrefixMatch> MatchQuote(std::u32string_view line) {
    size_t i = 0;
    size_t spaces = 0;
    while (i < line.size() && line[i] == U' ' && spaces < 3) {
        ++i;
        ++spaces;
    }
    // Require a space after ">", or the end of the line. That keeps >= and
    // >5 from looking like a blockquote, and still matches "> quoted text".
    if (i >= line.size() || line[i] != U'>') {
        return std::nullopt;
    }
    ++i;
    if (i < line.size() && line[i] != U' ') {
        return std::nullopt;
    }
    if (i < line.size() && line[i] == U' ') {
        ++i;
    }
    return PrefixMatch{i, "Markdown blockquote"};
}

std::optional<PrefixMatch> MatchHeading(std::u32string_view line) {
    size_t i = 0;
    size_t spaces = 0;
    while (i < line.size() && line[i] == U' ' && spaces < 3) {
        ++i;
        ++spaces;
    }
    const size_t hash_at = i;
    size_t hashes = 0;
    while (i < line.size() && line[i] == U'#' && hashes < 7) {
        ++i;
        ++hashes;
    }
    if (hashes < 1 || hashes > 6 || i == hash_at) {
        return std::nullopt;
    }
    if (i >= line.size() || !IsMdSpace(line[i])) {
        return std::nullopt;
    }
    while (i < line.size() && IsMdSpace(line[i])) {
        ++i;
    }
    return PrefixMatch{i, "Markdown heading"};
}

std::optional<PrefixMatch> MatchList(std::u32string_view line) {
    size_t i = 0;
    while (i < line.size() && i < 7 && (line[i] == U' ' || line[i] == U'\t')) {
        ++i;
    }
    if (i >= line.size()) {
        return std::nullopt;
    }
    const char32_t c = line[i];
    if (c == U'-' || c == U'*' || c == U'+') {
        size_t j = i + 1;
        if (j >= line.size() || !IsMdSpace(line[j])) {
            return std::nullopt;
        }
        while (j < line.size() && IsMdSpace(line[j])) {
            ++j;
        }
        return PrefixMatch{j, "Markdown list marker"};
    }
    size_t j = i;
    int digits = 0;
    while (j < line.size() && line[j] >= U'0' && line[j] <= U'9' && digits < 3) {
        ++j;
        ++digits;
    }
    if (digits < 1 || digits > 3) {
        return std::nullopt;
    }
    if (j < line.size() && line[j] >= U'0' && line[j] <= U'9') {
        return std::nullopt;
    }
    if (j >= line.size() || (line[j] != U'.' && line[j] != U')')) {
        return std::nullopt;
    }
    ++j;
    if (j >= line.size() || !IsMdSpace(line[j])) {
        return std::nullopt;
    }
    while (j < line.size() && IsMdSpace(line[j])) {
        ++j;
    }
    return PrefixMatch{j, "Markdown list marker"};
}

std::optional<PrefixMatch> MatchLinePrefix(std::u32string_view line) {
    if (auto q = MatchQuote(line)) {
        return q;
    }
    if (auto h = MatchHeading(line)) {
        return h;
    }
    if (auto l = MatchList(line)) {
        return l;
    }
    return std::nullopt;
}

bool IsHorizontalRule(std::u32string_view line) {
    size_t i = 0;
    while (i < line.size() && IsMdSpace(line[i])) {
        ++i;
    }
    if (i >= line.size()) {
        return false;
    }
    const char32_t mark = line[i];
    if (mark != U'-' && mark != U'*' && mark != U'_') {
        return false;
    }
    int count = 0;
    for (; i < line.size(); ++i) {
        if (line[i] == mark) {
            ++count;
        } else if (IsMdSpace(line[i])) {
            continue;
        } else {
            return false;
        }
    }
    return count >= 3;
}

// Fence of backticks or tildes. When closing is true, only whitespace may
// follow the marker (a closing fence has no info string).
bool MatchFence(std::u32string_view line, char32_t& ch, int& length, bool closing) {
    size_t i = 0;
    size_t spaces = 0;
    while (i < line.size() && line[i] == U' ' && spaces < 3) {
        ++i;
        ++spaces;
    }
    if (i >= line.size()) {
        return false;
    }
    const char32_t c = line[i];
    if (c != U'`' && c != U'~') {
        return false;
    }
    const size_t start = i;
    while (i < line.size() && line[i] == c) {
        ++i;
    }
    const int n = static_cast<int>(i - start);
    if (n < 3) {
        return false;
    }
    if (c == U'`') {
        for (size_t k = i; k < line.size(); ++k) {
            if (line[k] == U'`') {
                return false;
            }
        }
    }
    if (closing) {
        for (size_t k = i; k < line.size(); ++k) {
            if (line[k] != U' ' && line[k] != U'\t') {
                return false;
            }
        }
    }
    ch = c;
    length = n;
    return true;
}

struct InlineMatch {
    size_t start = 0;
    size_t end = 0;
    size_t keep_start = 0;
    size_t keep_end = 0;
    const char* name = "";
    bool recurse = false;
};

bool ContentEdgesOk(std::u32string_view t, size_t b, size_t e, size_t max_len, bool allow_edge_space) {
    if (e <= b || e - b > max_len) {
        return false;
    }
    if (!allow_edge_space) {
        if (t[b] == U' ' || t[b] == U'\t' || t[e - 1] == U' ' || t[e - 1] == U'\t') {
            return false;
        }
    }
    return true;
}

std::optional<InlineMatch> TryLink(std::u32string_view t, size_t i) {
    const size_t n = t.size();
    bool image = false;
    size_t bracket = i;
    if (t[i] == U'!') {
        if (i + 1 >= n || t[i + 1] != U'[') {
            return std::nullopt;
        }
        if (i > 0 && t[i - 1] == U'\\') {
            return std::nullopt;
        }
        image = true;
        bracket = i + 1;
    } else if (t[i] != U'[') {
        return std::nullopt;
    }
    if (!image) {
        if (i > 0 && (t[i - 1] == U'\\' || IsWordChar(t[i - 1]))) {
            return std::nullopt;
        }
    }
    const size_t text_at = bracket + 1;
    size_t j = text_at;
    while (j < n && j - text_at < 500 && t[j] != U']' && t[j] != U'[') {
        ++j;
    }
    if (j >= n || t[j] != U']' || j == text_at) {
        return std::nullopt;
    }
    if (j + 1 >= n || t[j + 1] != U'(') {
        return std::nullopt;
    }
    const size_t url_at = j + 2;
    size_t k = url_at;
    while (k < n && k - url_at < 2000 && t[k] != U')' && t[k] != U' ' && t[k] != U'\t') {
        ++k;
    }
    if (k >= n || t[k] != U')' || k == url_at) {
        return std::nullopt;
    }
    InlineMatch m;
    m.start = i;
    m.end = k + 1;
    m.keep_start = text_at;
    m.keep_end = j;
    m.name = image ? "Markdown image" : "Markdown link";
    m.recurse = true;
    return m;
}

std::optional<InlineMatch> TryCode(std::u32string_view t, size_t i) {
    if (t[i] != U'`') {
        return std::nullopt;
    }
    if (i > 0 && (t[i - 1] == U'\\' || IsWordChar(t[i - 1]))) {
        return std::nullopt;
    }
    const size_t b = i + 1;
    size_t j = b;
    while (j < t.size() && t[j] != U'`') {
        ++j;
    }
    if (j >= t.size() || !ContentEdgesOk(t, b, j, 300, true)) {
        return std::nullopt;
    }
    if (j + 1 < t.size() && IsWordChar(t[j + 1])) {
        return std::nullopt;
    }
    InlineMatch m;
    m.start = i;
    m.end = j + 1;
    m.keep_start = b;
    m.keep_end = j;
    m.name = "Markdown code";
    m.recurse = false;
    return m;
}

std::optional<InlineMatch> TryStrike(std::u32string_view t, size_t i) {
    const size_t n = t.size();
    if (t[i] != U'~' || i + 1 >= n || t[i + 1] != U'~') {
        return std::nullopt;
    }
    if (i > 0 && (t[i - 1] == U'\\' || IsWordChar(t[i - 1]))) {
        return std::nullopt;
    }
    const size_t b = i + 2;
    size_t j = b;
    while (j + 1 < n && !(t[j] == U'~' && t[j + 1] == U'~')) {
        ++j;
    }
    if (j + 1 >= n || t[j] != U'~' || t[j + 1] != U'~') {
        return std::nullopt;
    }
    if (!ContentEdgesOk(t, b, j, 500, false)) {
        return std::nullopt;
    }
    if (j + 2 < n && IsWordChar(t[j + 2])) {
        return std::nullopt;
    }
    InlineMatch m;
    m.start = i;
    m.end = j + 2;
    m.keep_start = b;
    m.keep_end = j;
    m.name = "Markdown strike";
    m.recurse = true;
    return m;
}

std::optional<InlineMatch> TryUnderBold(std::u32string_view t, size_t i) {
    // Double underscores count only when the text inside has a space, so
    // __init__ and snake_case are not treated as markdown.
    const size_t n = t.size();
    if (t[i] != U'_' || i + 1 >= n || t[i + 1] != U'_') {
        return std::nullopt;
    }
    if (i > 0 && (t[i - 1] == U'\\' || t[i - 1] == U'_' || IsWordChar(t[i - 1]))) {
        return std::nullopt;
    }
    const size_t b = i + 2;
    if (b < n && t[b] == U'_') {
        return std::nullopt;
    }
    size_t j = b;
    bool has_space = false;
    while (j + 1 < n && !(t[j] == U'_' && t[j + 1] == U'_')) {
        if (IsMdSpace(t[j])) {
            has_space = true;
        }
        ++j;
    }
    if (!has_space || j + 1 >= n || t[j] != U'_' || t[j + 1] != U'_') {
        return std::nullopt;
    }
    if (j > b && t[j - 1] == U'_') {
        return std::nullopt;
    }
    if (!ContentEdgesOk(t, b, j, 500, false)) {
        return std::nullopt;
    }
    if (j + 2 < n && IsWordChar(t[j + 2])) {
        return std::nullopt;
    }
    InlineMatch m;
    m.start = i;
    m.end = j + 2;
    m.keep_start = b;
    m.keep_end = j;
    m.name = "Markdown bold";
    m.recurse = true;
    return m;
}

std::optional<InlineMatch> TryAsterisk(std::u32string_view t, size_t i) {
    const size_t n = t.size();
    if (t[i] != U'*') {
        return std::nullopt;
    }
    if (i > 0 && t[i - 1] == U'\\') {
        return std::nullopt;
    }
    size_t run = 0;
    while (i + run < n && t[i + run] == U'*') {
        ++run;
    }

    if (run >= 3) {
        const size_t b = i + run;
        size_t j = b;
        while (j < n && t[j] != U'*') {
            ++j;
        }
        if (j > b && j < n) {
            size_t k = j;
            while (k < n && t[k] == U'*') {
                ++k;
            }
            if (k - j >= 3 && ContentEdgesOk(t, b, j, 500, false)) {
                InlineMatch m;
                m.start = i;
                m.end = k;
                m.keep_start = b;
                m.keep_end = j;
                m.name = "Markdown bold";
                m.recurse = true;
                return m;
            }
        }
    }

    if (run >= 2) {
        const size_t b = i + 2;
        size_t j = b;
        while (j + 1 < n && !(t[j] == U'*' && t[j + 1] == U'*')) {
            ++j;
        }
        if (j + 1 < n && t[j] == U'*' && t[j + 1] == U'*' && ContentEdgesOk(t, b, j, 500, false)) {
            InlineMatch m;
            m.start = i;
            m.end = j + 2;
            m.keep_start = b;
            m.keep_end = j;
            m.name = "Markdown bold";
            m.recurse = true;
            return m;
        }
    }

    if (run >= 1) {
        if (i > 0 && IsWordChar(t[i - 1])) {
            return std::nullopt;
        }
        const size_t b = i + 1;
        size_t j = b;
        while (j < n && t[j] != U'*') {
            ++j;
        }
        if (j < n && t[j] == U'*' && ContentEdgesOk(t, b, j, 300, false)) {
            if (j + 1 < n && (t[j + 1] == U'*' || IsWordChar(t[j + 1]))) {
                return std::nullopt;
            }
            InlineMatch m;
            m.start = i;
            m.end = j + 1;
            m.keep_start = b;
            m.keep_end = j;
            m.name = "Markdown italic";
            m.recurse = true;
            return m;
        }
    }
    return std::nullopt;
}

std::optional<InlineMatch> MatchInlineAt(std::u32string_view t, size_t i) {
    if (i >= t.size()) {
        return std::nullopt;
    }
    if (auto m = TryLink(t, i)) {
        return m;
    }
    if (auto m = TryCode(t, i)) {
        return m;
    }
    if (auto m = TryStrike(t, i)) {
        return m;
    }
    if (auto m = TryUnderBold(t, i)) {
        return m;
    }
    if (auto m = TryAsterisk(t, i)) {
        return m;
    }
    return std::nullopt;
}

void AddMarkdown(std::vector<Finding>& out, size_t start, size_t end, const char* name) {
    if (end <= start) {
        return;
    }
    Finding f;
    f.start = start;
    f.end = end;
    f.kind = IssueKind::Markdown;
    f.name = name;
    out.push_back(std::move(f));
}

void ScanInline(const std::u32string& text, size_t begin, size_t end, std::vector<Finding>& out, int depth) {
    if (depth > 6 || begin >= end || end > text.size()) {
        return;
    }
    const std::u32string_view view(text.data() + begin, end - begin);
    for (size_t i = 0; i < view.size();) {
        auto m = MatchInlineAt(view, i);
        if (!m || m->end <= i) {
            ++i;
            continue;
        }
        AddMarkdown(out, begin + m->start, begin + m->end, m->name);
        if (m->recurse && m->keep_end > m->keep_start) {
            ScanInline(text, begin + m->keep_start, begin + m->keep_end, out, depth + 1);
        }
        i = m->end;
    }
}

std::u32string StripInline(std::u32string_view t, int depth) {
    if (depth > 6) {
        return std::u32string(t);
    }
    std::u32string out;
    out.reserve(t.size());
    for (size_t i = 0; i < t.size();) {
        auto m = MatchInlineAt(t, i);
        if (!m || m->end <= i) {
            out.push_back(t[i]);
            ++i;
            continue;
        }
        const std::u32string_view inner = t.substr(m->keep_start, m->keep_end - m->keep_start);
        if (m->recurse) {
            out += StripInline(inner, depth + 1);
        } else {
            out.append(inner.begin(), inner.end());
        }
        i = m->end;
    }
    return out;
}

struct LineSlice {
    size_t begin = 0;
    size_t end = 0;
    std::u32string ending;
    size_t next = 0;
};

bool NextLine(std::u32string_view text, size_t at, LineSlice& line) {
    if (at > text.size()) {
        return false;
    }
    if (at == text.size()) {
        return false;
    }
    size_t i = at;
    while (i < text.size() && text[i] != U'\n' && text[i] != U'\r') {
        ++i;
    }
    line.begin = at;
    line.end = i;
    line.ending.clear();
    if (i < text.size() && text[i] == U'\r') {
        line.ending.push_back(U'\r');
        ++i;
    }
    if (i < text.size() && text[i] == U'\n') {
        line.ending.push_back(U'\n');
        ++i;
    }
    line.next = i;
    return true;
}

std::u32string StripOneLine(std::u32string_view line) {
    std::u32string cur(line);
    while (auto p = MatchLinePrefix(cur)) {
        if (p->end == 0 || p->end > cur.size()) {
            break;
        }
        cur.erase(0, p->end);
    }
    if (IsHorizontalRule(cur)) {
        return std::u32string();
    }
    return StripInline(cur, 0);
}

const char* InvisibleLabel(char32_t cp) {
    switch (cp) {
        case 0x0000:
            return "[NUL]";
        case 0x00AD:
            return "[SHY]";
        case 0x034F:
            return "[CGJ]";
        case 0x061C:
            return "[ALM]";
        case 0x180E:
            return "[MVS]";
        case 0x200B:
            return "[ZWSP]";
        case 0x200C:
            return "[ZWNJ]";
        case 0x200D:
            return "[ZWJ]";
        case 0x200E:
            return "[LRM]";
        case 0x200F:
            return "[RLM]";
        case 0x2028:
            return "[LS]";
        case 0x2029:
            return "[PS]";
        case 0x202A:
            return "[LRE]";
        case 0x202B:
            return "[RLE]";
        case 0x202C:
            return "[PDF]";
        case 0x202D:
            return "[LRO]";
        case 0x202E:
            return "[RLO]";
        case 0x2060:
            return "[WJ]";
        case 0x2061:
            return "[FA]";
        case 0x2062:
            return "[IT]";
        case 0x2063:
            return "[IS]";
        case 0x2064:
            return "[IP]";
        case 0x2066:
            return "[LRI]";
        case 0x2067:
            return "[RLI]";
        case 0x2068:
            return "[FSI]";
        case 0x2069:
            return "[PDI]";
        case 0xFEFF:
            return "[BOM]";
        case 0xFFF9:
            return "[IAA]";
        case 0xFFFA:
            return "[IAS]";
        case 0xFFFB:
            return "[IAT]";
        default:
            return nullptr;
    }
}

void AppendCodePoint(std::u16string& out, char32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        cp = 0xFFFD;
    }
    if (cp < 0x10000) {
        out.push_back(static_cast<char16_t>(cp));
        return;
    }
    cp -= 0x10000;
    out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
    out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
}

void AppendAscii(std::u16string& out, const char* s) {
    while (*s) {
        out.push_back(static_cast<char16_t>(*s++));
    }
}

}  // namespace

CharClass ClassifyChar(char32_t cp) {
    if (cp == 0x2028 || cp == 0x2029) {
        return CharClass::LineSeparator;
    }
    if (IsInvisibleChar(cp)) {
        return CharClass::Invisible;
    }
    if (IsUnusualSpace(cp)) {
        return CharClass::UnusualSpace;
    }
    switch (cp) {
        case 0x2011:
        case 0x2012:
        case 0x2013:
        case 0x2014:
        case 0x2015:
        case 0x2018:
        case 0x2019:
        case 0x201A:
        case 0x201B:
        case 0x201C:
        case 0x201D:
        case 0x201E:
        case 0x201F:
        case 0x2026:
            return CharClass::Typographic;
        default:
            return CharClass::Normal;
    }
}

const char* CharacterName(char32_t cp) {
    switch (cp) {
        case 0x00AD:
            return "SOFT HYPHEN";
        case 0x034F:
            return "COMBINING GRAPHEME JOINER";
        case 0x061C:
            return "ARABIC LETTER MARK";
        case 0x180E:
            return "MONGOLIAN VOWEL SEPARATOR";
        case 0x200B:
            return "ZERO WIDTH SPACE";
        case 0x200C:
            return "ZERO WIDTH NON-JOINER";
        case 0x200D:
            return "ZERO WIDTH JOINER";
        case 0x200E:
            return "LEFT-TO-RIGHT MARK";
        case 0x200F:
            return "RIGHT-TO-LEFT MARK";
        case 0x2028:
            return "LINE SEPARATOR";
        case 0x2029:
            return "PARAGRAPH SEPARATOR";
        case 0x202A:
            return "LEFT-TO-RIGHT EMBEDDING";
        case 0x202B:
            return "RIGHT-TO-LEFT EMBEDDING";
        case 0x202C:
            return "POP DIRECTIONAL FORMATTING";
        case 0x202D:
            return "LEFT-TO-RIGHT OVERRIDE";
        case 0x202E:
            return "RIGHT-TO-LEFT OVERRIDE";
        case 0x2060:
            return "WORD JOINER";
        case 0x2061:
            return "FUNCTION APPLICATION";
        case 0x2062:
            return "INVISIBLE TIMES";
        case 0x2063:
            return "INVISIBLE SEPARATOR";
        case 0x2064:
            return "INVISIBLE PLUS";
        case 0x2066:
            return "LEFT-TO-RIGHT ISOLATE";
        case 0x2067:
            return "RIGHT-TO-LEFT ISOLATE";
        case 0x2068:
            return "FIRST STRONG ISOLATE";
        case 0x2069:
            return "POP DIRECTIONAL ISOLATE";
        case 0x206A:
            return "INHIBIT SYMMETRIC SWAPPING";
        case 0x206B:
            return "ACTIVATE SYMMETRIC SWAPPING";
        case 0x206C:
            return "INHIBIT ARABIC FORM SHAPING";
        case 0x206D:
            return "ACTIVATE ARABIC FORM SHAPING";
        case 0x206E:
            return "NATIONAL DIGIT SHAPES";
        case 0x206F:
            return "NOMINAL DIGIT SHAPES";
        case 0xFEFF:
            return "BYTE ORDER MARK";
        case 0xFFF9:
            return "INTERLINEAR ANNOTATION ANCHOR";
        case 0xFFFA:
            return "INTERLINEAR ANNOTATION SEPARATOR";
        case 0xFFFB:
            return "INTERLINEAR ANNOTATION TERMINATOR";
        case 0xE0001:
            return "LANGUAGE TAG";
        case 0x00A0:
            return "NO-BREAK SPACE";
        case 0x1680:
            return "OGHAM SPACE MARK";
        case 0x2000:
            return "EN QUAD";
        case 0x2001:
            return "EM QUAD";
        case 0x2002:
            return "EN SPACE";
        case 0x2003:
            return "EM SPACE";
        case 0x2004:
            return "THREE-PER-EM SPACE";
        case 0x2005:
            return "FOUR-PER-EM SPACE";
        case 0x2006:
            return "SIX-PER-EM SPACE";
        case 0x2007:
            return "FIGURE SPACE";
        case 0x2008:
            return "PUNCTUATION SPACE";
        case 0x2009:
            return "THIN SPACE";
        case 0x200A:
            return "HAIR SPACE";
        case 0x202F:
            return "NARROW NO-BREAK SPACE";
        case 0x205F:
            return "MEDIUM MATHEMATICAL SPACE";
        case 0x3000:
            return "IDEOGRAPHIC SPACE";
        case 0x2011:
            return "NON-BREAKING HYPHEN";
        case 0x2012:
            return "FIGURE DASH";
        case 0x2013:
            return "EN DASH";
        case 0x2014:
            return "EM DASH";
        case 0x2015:
            return "HORIZONTAL BAR";
        case 0x2018:
            return "LEFT SINGLE QUOTATION MARK";
        case 0x2019:
            return "RIGHT SINGLE QUOTATION MARK";
        case 0x201A:
            return "SINGLE LOW-9 QUOTATION MARK";
        case 0x201B:
            return "SINGLE HIGH-REVERSED-9 QUOTATION MARK";
        case 0x201C:
            return "LEFT DOUBLE QUOTATION MARK";
        case 0x201D:
            return "RIGHT DOUBLE QUOTATION MARK";
        case 0x201E:
            return "DOUBLE LOW-9 QUOTATION MARK";
        case 0x201F:
            return "DOUBLE HIGH-REVERSED-9 QUOTATION MARK";
        case 0x2026:
            return "HORIZONTAL ELLIPSIS";
        default:
            break;
    }
    if (cp < 0x20 || cp == 0x7F || (cp >= 0x80 && cp <= 0x9F)) {
        return "CONTROL CHARACTER";
    }
    if (cp >= 0xE0020 && cp <= 0xE007F) {
        return "TAG CHARACTER";
    }
    return "UNICODE CHARACTER";
}

std::u32string TypographicAscii(char32_t cp) {
    switch (cp) {
        case 0x2011:
        case 0x2012:
        case 0x2013:
        case 0x2014:
        case 0x2015:
            return std::u32string(1, U'-');
        case 0x2018:
        case 0x2019:
        case 0x201A:
        case 0x201B:
            return std::u32string(1, U'\'');
        case 0x201C:
        case 0x201D:
        case 0x201E:
        case 0x201F:
            return std::u32string(1, U'"');
        case 0x2026:
            return std::u32string(U"...");
        default:
            return std::u32string();
    }
}

bool SpanWhitelisted(const std::vector<char32_t>& allowed, std::u32string_view text, size_t start, size_t end) {
    for (size_t i = start; i < end && i < text.size(); ++i) {
        if (OnList(allowed, text[i])) {
            return true;
        }
    }
    return false;
}

// Longest match at pos. A tie keeps the earlier rule. A match that contains a
// whitelisted character is skipped, and a shorter rule may still match.
const ReplacementRule* MatchReplacementAt(std::u32string_view text,
                                          size_t pos,
                                          const std::vector<ReplacementRule>& rules,
                                          const std::vector<char32_t>& allowed) {
    const ReplacementRule* best = nullptr;
    for (const ReplacementRule& rule : rules) {
        if (rule.replace.empty() || pos + rule.replace.size() > text.size()) {
            continue;
        }
        if (text.compare(pos, rule.replace.size(), rule.replace) != 0) {
            continue;
        }
        if (SpanWhitelisted(allowed, text, pos, pos + rule.replace.size())) {
            continue;
        }
        if (!best || rule.replace.size() > best->replace.size()) {
            best = &rule;
        }
    }
    return best;
}

std::string ReplacementLabel(const ReplacementRule& rule) {
    std::string label = "Custom replacement: ";
    label += Utf32ToUtf8(rule.replace);
    if (rule.replace.size() == 1) {
        label += " (";
        label += FormatCodePoint(rule.replace[0]);
        label += ")";
    }
    label += " -> \"";
    label += Utf32ToUtf8(rule.with);
    label += "\"";
    return label;
}

std::vector<ReplacementRule> DefaultReplacements() {
    const struct {
        char32_t from;
        const char* to;
    } rows[] = {
        {0x2192, "->"},  {0x2190, "<-"},  {0x2194, "<->"}, {0x21D2, "=>"},
        {0x21D0, "<="},  {0x21D4, "<=>"}, {0x00D7, "x"},  {0x00F7, "/"},
        {0x2260, "!="},  {0x2264, "<="},  {0x2265, ">="}, {0x00B1, "+/-"},
    };
    std::vector<ReplacementRule> rules;
    rules.reserve(sizeof(rows) / sizeof(rows[0]));
    for (const auto& row : rows) {
        ReplacementRule rule;
        rule.replace.assign(1, row.from);
        rule.with = Utf8ToUtf32(row.to);
        rules.push_back(std::move(rule));
    }
    return rules;
}

Analysis AnalyzeText(std::u32string_view text,
                     const std::vector<char32_t>& whitelist,
                     const std::vector<ReplacementRule>& replacements) {
    const std::vector<char32_t> allowed = SortedWhitelist(whitelist);
    Analysis result;
    const std::u32string owned(text);
    result.findings.reserve(64);

    for (size_t i = 0; i < owned.size(); ++i) {
        const char32_t cp = owned[i];
        if (OnList(allowed, cp)) {
            continue;
        }
        const CharClass cls = ClassifyChar(cp);
        if (cls == CharClass::Normal) {
            continue;
        }
        Finding f;
        f.start = i;
        f.end = i + 1;
        f.codepoint = cp;
        f.name = CharacterName(cp);
        if (cls == CharClass::UnusualSpace) {
            f.kind = IssueKind::UnusualSpace;
        } else if (cls == CharClass::Typographic) {
            f.kind = IssueKind::Typographic;
        } else {
            f.kind = IssueKind::Invisible;
        }
        result.findings.push_back(std::move(f));
    }

    bool in_fence = false;
    char32_t fence_char = 0;
    int fence_len = 0;
    size_t at = 0;
    LineSlice line;
    while (NextLine(owned, at, line)) {
        const std::u32string_view view(owned.data() + line.begin, line.end - line.begin);
        char32_t ch = 0;
        int len = 0;
        if (!in_fence) {
            if (MatchFence(view, ch, len, false)) {
                AddMarkdown(result.findings, line.begin, line.end, "Markdown code fence");
                in_fence = true;
                fence_char = ch;
                fence_len = len;
                at = line.next;
                continue;
            }
        } else {
            if (MatchFence(view, ch, len, true) && ch == fence_char && len >= fence_len) {
                AddMarkdown(result.findings, line.begin, line.end, "Markdown code fence");
                in_fence = false;
                at = line.next;
                continue;
            }
            at = line.next;
            continue;
        }

        if (IsHorizontalRule(view)) {
            AddMarkdown(result.findings, line.begin, line.end, "Markdown horizontal rule");
            at = line.next;
            continue;
        }

        size_t local = 0;
        while (auto p = MatchLinePrefix(view.substr(local))) {
            if (p->end == 0) {
                break;
            }
            AddMarkdown(result.findings, line.begin + local, line.begin + local + p->end, p->name);
            local += p->end;
            if (local > view.size()) {
                local = view.size();
                break;
            }
        }
        const std::u32string_view rest = view.substr(local);
        if (IsHorizontalRule(rest)) {
            AddMarkdown(result.findings, line.begin + local, line.end, "Markdown horizontal rule");
        } else if (local < view.size()) {
            ScanInline(owned, line.begin + local, line.end, result.findings, 0);
        }
        at = line.next;
    }

    // Custom replacements are character substitutions, like typographic
    // punctuation. They are flagged inside fenced code as well. Markdown is
    // the check that skips a fence interior.
    for (size_t i = 0; i < owned.size();) {
        const ReplacementRule* rule = MatchReplacementAt(owned, i, replacements, allowed);
        if (!rule) {
            ++i;
            continue;
        }
        Finding f;
        f.start = i;
        f.end = i + rule->replace.size();
        f.kind = IssueKind::Replacement;
        f.codepoint = rule->replace[0];
        f.replace = rule->replace;
        f.with = rule->with;
        f.name = ReplacementLabel(*rule);
        result.findings.push_back(std::move(f));
        i += rule->replace.size();
    }

    std::stable_sort(result.findings.begin(), result.findings.end(),
                     [](const Finding& a, const Finding& b) {
                         if (a.start != b.start) {
                             return a.start < b.start;
                         }
                         if (a.end != b.end) {
                             return a.end > b.end;
                         }
                         if (a.kind != b.kind) {
                             return static_cast<int>(a.kind) < static_cast<int>(b.kind);
                         }
                         return a.name < b.name;
                     });
    return result;
}

std::u32string CleanText(std::u32string_view text,
                         CleanOptions options,
                         const std::vector<char32_t>& whitelist,
                         const std::vector<ReplacementRule>& replacements) {
    const std::vector<char32_t> allowed = SortedWhitelist(whitelist);
    std::u32string norm;
    norm.reserve(text.size());
    for (size_t i = 0; i < text.size();) {
        if (options.apply_replacements) {
            const ReplacementRule* rule = MatchReplacementAt(text, i, replacements, allowed);
            if (rule) {
                norm += rule->with;
                i += rule->replace.size();
                continue;
            }
        }
        const char32_t cp = text[i];
        ++i;
        if (OnList(allowed, cp)) {
            norm.push_back(cp);
            continue;
        }
        switch (ClassifyChar(cp)) {
            case CharClass::Invisible:
                break;
            case CharClass::LineSeparator:
                norm.push_back(U'\n');
                break;
            case CharClass::UnusualSpace:
                norm.push_back(U' ');
                break;
            case CharClass::Typographic:
                if (options.replace_typographic) {
                    norm += TypographicAscii(cp);
                } else {
                    norm.push_back(cp);
                }
                break;
            case CharClass::Normal:
                norm.push_back(cp);
                break;
        }
    }
    if (!options.strip_markdown) {
        return norm;
    }

    std::u32string out;
    out.reserve(norm.size());
    bool in_fence = false;
    char32_t fence_char = 0;
    int fence_len = 0;
    size_t at = 0;
    LineSlice line;
    bool any = false;
    while (NextLine(norm, at, line)) {
        any = true;
        const std::u32string_view view(norm.data() + line.begin, line.end - line.begin);
        char32_t ch = 0;
        int len = 0;
        if (!in_fence) {
            if (MatchFence(view, ch, len, false)) {
                in_fence = true;
                fence_char = ch;
                fence_len = len;
                at = line.next;
                continue;
            }
        } else {
            if (MatchFence(view, ch, len, true) && ch == fence_char && len >= fence_len) {
                in_fence = false;
                at = line.next;
                continue;
            }
            out.append(view.begin(), view.end());
            out += line.ending;
            at = line.next;
            continue;
        }

        if (IsHorizontalRule(view)) {
            at = line.next;
            continue;
        }
        std::u32string stripped = StripOneLine(view);
        // A line that was only a marker (">" or "---" after a quote) becomes
        // empty. Keep the line ending so the surrounding lines stay apart,
        // except a horizontal rule, which is removed with its ending.
        if (!(stripped.empty() && IsHorizontalRule(view))) {
            out += stripped;
            out += line.ending;
        }
        at = line.next;
    }
    if (!any) {
        return norm;
    }
    return out;
}

DisplayText BuildDisplay(std::u32string_view text, const std::vector<Finding>& findings) {
    std::vector<char> show_invisible(text.size(), 0);
    std::vector<char> show_space(text.size(), 0);
    for (const Finding& f : findings) {
        if (f.end != f.start + 1 || f.start >= text.size()) {
            continue;
        }
        if (f.kind == IssueKind::Invisible) {
            show_invisible[f.start] = 1;
        } else if (f.kind == IssueKind::UnusualSpace) {
            show_space[f.start] = 1;
        }
    }

    DisplayText display;
    std::vector<size_t> unit_at(text.size() + 1, 0);
    display.text.reserve(text.size());
    for (size_t i = 0; i < text.size(); ++i) {
        unit_at[i] = display.text.size();
        const char32_t cp = text[i];
        if (show_invisible[i]) {
            if (const char* label = InvisibleLabel(cp)) {
                AppendAscii(display.text, label);
            } else if (cp >= 0xE0001 && cp <= 0xE007F) {
                AppendAscii(display.text, "[TAG]");
            } else {
                AppendAscii(display.text, "[");
                AppendAscii(display.text, FormatCodePoint(cp).c_str());
                AppendAscii(display.text, "]");
            }
        } else if (show_space[i]) {
            display.text.push_back(static_cast<char16_t>(0x00B7));
        } else if (cp == 0) {
            // A literal NUL would truncate the preview control. Show it as text.
            AppendAscii(display.text, "[NUL]");
        } else {
            AppendCodePoint(display.text, cp);
        }
    }
    unit_at[text.size()] = display.text.size();

    display.ranges.reserve(findings.size());
    for (size_t i = 0; i < findings.size(); ++i) {
        const Finding& f = findings[i];
        if (f.start > text.size() || f.end > text.size() || f.end <= f.start) {
            continue;
        }
        DisplayRange r;
        r.start = unit_at[f.start];
        r.end = unit_at[f.end];
        r.kind = f.kind;
        r.finding_index = i;
        if (r.end > r.start) {
            display.ranges.push_back(r);
        }
    }
    return display;
}

std::string DescribeFinding(const Finding& finding) {
    std::string pos;
    if (finding.end <= finding.start + 1) {
        pos = "Position " + std::to_string(finding.start + 1);
    } else {
        pos = "Positions " + std::to_string(finding.start + 1) + "-" + std::to_string(finding.end);
    }
    if (finding.kind == IssueKind::Markdown) {
        return pos + ": " + finding.name;
    }
    const char* category = "Invisible";
    if (finding.kind == IssueKind::UnusualSpace) {
        category = "Unusual space";
    } else if (finding.kind == IssueKind::Typographic) {
        category = "Typographic";
    } else if (finding.kind == IssueKind::Replacement) {
        return pos + ": " + finding.name;
    }
    return pos + ": " + category + " " + FormatCodePoint(finding.codepoint) + " " + finding.name;
}

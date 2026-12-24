#include "config.h"

#include "unicode.h"

#include <algorithm>
#include <cstddef>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#else
#include <fstream>
#endif

namespace {

std::u32string Trim(std::u32string_view in) {
    size_t b = 0;
    while (b < in.size() && (in[b] == U' ' || in[b] == U'\t')) {
        ++b;
    }
    size_t e = in.size();
    while (e > b && (in[e - 1] == U' ' || in[e - 1] == U'\t')) {
        --e;
    }
    return std::u32string(in.substr(b, e - b));
}

std::u32string LowerAscii(std::u32string s) {
    for (char32_t& c : s) {
        if (c >= U'A' && c <= U'Z') {
            c = c - U'A' + U'a';
        }
    }
    return s;
}

bool EqualsIgnoreCase(std::u32string_view a, std::u32string_view b) {
    if (a.size() != b.size()) {
        return false;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        char32_t ca = a[i];
        char32_t cb = b[i];
        if (ca >= U'A' && ca <= U'Z') {
            ca = ca - U'A' + U'a';
        }
        if (cb >= U'A' && cb <= U'Z') {
            cb = cb - U'A' + U'a';
        }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

bool IsComment(std::u32string_view trimmed) {
    return !trimmed.empty() && (trimmed[0] == U';' || trimmed[0] == U'#');
}

bool ParseHeader(std::u32string_view trimmed, std::u32string& name) {
    if (trimmed.size() < 3 || trimmed.front() != U'[' || trimmed.back() != U']') {
        return false;
    }
    name = LowerAscii(Trim(trimmed.substr(1, trimmed.size() - 2)));
    return !name.empty();
}

std::vector<std::u32string> SplitLines(const std::u32string& text) {
    std::vector<std::u32string> lines;
    std::u32string cur;
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == U'\r') {
            lines.push_back(std::move(cur));
            cur.clear();
            if (i + 1 < text.size() && text[i + 1] == U'\n') {
                ++i;
            }
            continue;
        }
        if (text[i] == U'\n') {
            lines.push_back(std::move(cur));
            cur.clear();
            continue;
        }
        cur.push_back(text[i]);
    }
    if (!cur.empty()) {
        lines.push_back(std::move(cur));
    }
    return lines;
}

std::u32string DecodeBytes(std::string_view bytes, std::string& warning) {
    if (bytes.size() >= 3 && static_cast<unsigned char>(bytes[0]) == 0xEF &&
        static_cast<unsigned char>(bytes[1]) == 0xBB &&
        static_cast<unsigned char>(bytes[2]) == 0xBF) {
        bool ok = true;
        auto text = Utf8ToUtf32(bytes.substr(3), &ok);
        if (!ok) {
            warning = "sanipaste.ini is not valid UTF-8. Some characters were replaced.";
        }
        return text;
    }
    if (bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0xFF &&
        static_cast<unsigned char>(bytes[1]) == 0xFE) {
        std::u16string u16;
        if ((bytes.size() - 2) % 2 != 0) {
            warning = "sanipaste.ini UTF-16 data is an odd number of bytes.";
        }
        for (size_t i = 2; i + 1 < bytes.size(); i += 2) {
            const auto lo = static_cast<unsigned char>(bytes[i]);
            const auto hi = static_cast<unsigned char>(bytes[i + 1]);
            u16.push_back(static_cast<char16_t>(lo | (hi << 8)));
        }
        return Utf16ToUtf32(u16);
    }
    if (bytes.size() >= 2 && static_cast<unsigned char>(bytes[0]) == 0xFE &&
        static_cast<unsigned char>(bytes[1]) == 0xFF) {
        std::u16string u16;
        if ((bytes.size() - 2) % 2 != 0) {
            warning = "sanipaste.ini UTF-16 data is an odd number of bytes.";
        }
        for (size_t i = 2; i + 1 < bytes.size(); i += 2) {
            const auto hi = static_cast<unsigned char>(bytes[i]);
            const auto lo = static_cast<unsigned char>(bytes[i + 1]);
            u16.push_back(static_cast<char16_t>(lo | (hi << 8)));
        }
        return Utf16ToUtf32(u16);
    }
    bool ok = true;
    auto text = Utf8ToUtf32(bytes, &ok);
    if (!ok) {
        warning = "sanipaste.ini is not valid UTF-8. Some characters were replaced.";
    }
    return text;
}

bool ParseHexDigits(std::u32string_view digits, char32_t& cp) {
    if (digits.empty() || digits.size() > 6) {
        return false;
    }
    uint32_t v = 0;
    for (char32_t c : digits) {
        int d = -1;
        if (c >= U'0' && c <= U'9') {
            d = static_cast<int>(c - U'0');
        } else if (c >= U'a' && c <= U'f') {
            d = static_cast<int>(c - U'a' + 10);
        } else if (c >= U'A' && c <= U'F') {
            d = static_cast<int>(c - U'A' + 10);
        } else {
            return false;
        }
        v = (v << 4) | static_cast<uint32_t>(d);
    }
    if (v > 0x10FFFF || (v >= 0xD800 && v <= 0xDFFF)) {
        return false;
    }
    cp = static_cast<char32_t>(v);
    return true;
}

bool AllDigits(std::u32string_view s) {
    if (s.empty()) {
        return false;
    }
    for (char32_t c : s) {
        if (c < U'0' || c > U'9') {
            return false;
        }
    }
    return true;
}

std::optional<ThemeChoice> ParseThemeToken(std::u32string_view token) {
    const std::u32string l = LowerAscii(std::u32string(token));
    if (l == U"system") {
        return ThemeChoice::System;
    }
    if (l == U"light") {
        return ThemeChoice::Light;
    }
    if (l == U"dark") {
        return ThemeChoice::Dark;
    }
    return std::nullopt;
}

std::optional<bool> ParseBoolToken(std::u32string_view token) {
    const std::u32string l = LowerAscii(std::u32string(token));
    if (l == U"1" || l == U"true" || l == U"yes" || l == U"on") {
        return true;
    }
    if (l == U"0" || l == U"false" || l == U"no" || l == U"off") {
        return false;
    }
    return std::nullopt;
}

std::u32string FirstToken(std::u32string_view value) {
    size_t i = 0;
    while (i < value.size() && value[i] != U' ' && value[i] != U'\t' && value[i] != U';' &&
           value[i] != U'#') {
        ++i;
    }
    return std::u32string(value.substr(0, i));
}

enum class ReadKind { Ok, NotFound, Error };

ReadKind ReadBinary(const std::filesystem::path& path, std::string& bytes, std::string& error) {
#ifdef _WIN32
    const std::wstring wide = path.wstring();
    HANDLE file = CreateFileW(wide.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr,
                              OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        const DWORD err = GetLastError();
        if (err == ERROR_FILE_NOT_FOUND || err == ERROR_PATH_NOT_FOUND) {
            return ReadKind::NotFound;
        }
        error = "Could not read sanipaste.ini.";
        return ReadKind::Error;
    }
    LARGE_INTEGER size{};
    if (!GetFileSizeEx(file, &size) || size.QuadPart < 0 || size.QuadPart > 8 * 1024 * 1024) {
        CloseHandle(file);
        error = "sanipaste.ini is too large or its size could not be read.";
        return ReadKind::Error;
    }
    bytes.resize(static_cast<size_t>(size.QuadPart));
    size_t got = 0;
    while (got < bytes.size()) {
        DWORD chunk = 0;
        const DWORD want = static_cast<DWORD>(std::min<size_t>(bytes.size() - got, 1 << 20));
        if (!ReadFile(file, bytes.data() + got, want, &chunk, nullptr)) {
            CloseHandle(file);
            error = "Could not read sanipaste.ini.";
            return ReadKind::Error;
        }
        if (chunk == 0) {
            break;
        }
        got += chunk;
    }
    CloseHandle(file);
    bytes.resize(got);
    return ReadKind::Ok;
#else
    std::error_code ec;
    if (!std::filesystem::exists(path, ec)) {
        return ReadKind::NotFound;
    }
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        error = "Could not read sanipaste.ini.";
        return ReadKind::Error;
    }
    in.seekg(0, std::ios::end);
    const auto len = in.tellg();
    if (len < 0 || static_cast<unsigned long long>(len) > 8ull * 1024ull * 1024ull) {
        error = "sanipaste.ini is too large or its size could not be read.";
        return ReadKind::Error;
    }
    in.seekg(0, std::ios::beg);
    bytes.resize(static_cast<size_t>(len));
    if (!bytes.empty()) {
        in.read(bytes.data(), static_cast<std::streamsize>(bytes.size()));
        if (!in) {
            error = "Could not read sanipaste.ini.";
            return ReadKind::Error;
        }
    }
    return ReadKind::Ok;
#endif
}

bool WriteBinary(const std::filesystem::path& path, std::string_view bytes, std::string& error) {
#ifdef _WIN32
    const std::wstring wide = path.wstring();
    HANDLE file = CreateFileW(wide.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL,
                              nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        error = "Could not write sanipaste.ini. The folder may be read-only.";
        return false;
    }
    size_t put = 0;
    while (put < bytes.size()) {
        DWORD chunk = 0;
        const DWORD want = static_cast<DWORD>(std::min<size_t>(bytes.size() - put, 1 << 20));
        if (!WriteFile(file, bytes.data() + put, want, &chunk, nullptr) || chunk == 0) {
            CloseHandle(file);
            error = "Could not write sanipaste.ini. The folder may be read-only.";
            return false;
        }
        put += chunk;
    }
    CloseHandle(file);
    return true;
#else
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) {
        error = "Could not write sanipaste.ini. The folder may be read-only.";
        return false;
    }
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    if (!out) {
        error = "Could not write sanipaste.ini. The folder may be read-only.";
        return false;
    }
    return true;
#endif
}

bool UpdateKeyLine(std::u32string& line, std::u32string_view key, std::u32string_view value) {
    size_t i = 0;
    while (i < line.size() && (line[i] == U' ' || line[i] == U'\t')) {
        ++i;
    }
    if (line.size() < i + key.size() || !EqualsIgnoreCase(std::u32string_view(line).substr(i, key.size()), key)) {
        return false;
    }
    size_t j = i + key.size();
    if (j < line.size() && (line[j] == U' ' || line[j] == U'\t')) {
        while (j < line.size() && (line[j] == U' ' || line[j] == U'\t')) {
            ++j;
        }
    }
    if (j >= line.size() || line[j] != U'=') {
        return false;
    }
    ++j;
    while (j < line.size() && (line[j] == U' ' || line[j] == U'\t')) {
        ++j;
    }
    size_t v = j;
    while (v < line.size() && line[v] != U' ' && line[v] != U'\t' && line[v] != U';' && line[v] != U'#') {
        ++v;
    }
    line.replace(j, v - j, value);
    return true;
}

std::string JoinLines(const std::vector<std::u32string>& lines) {
    std::u32string all;
    for (size_t i = 0; i < lines.size(); ++i) {
        if (i) {
            all += U"\r\n";
        }
        all += lines[i];
    }
    all += U"\r\n";
    std::string out = "\xEF\xBB\xBF";
    out += Utf32ToUtf8(all);
    return out;
}

}  // namespace

std::optional<char32_t> ParseWhitelistToken(std::u32string_view raw, std::string& error);

bool LooksLikeCodeToken(std::u32string_view token) {
    if (token.size() >= 2 && (token[0] == U'U' || token[0] == U'u') && token[1] == U'+') {
        return true;
    }
    if (token.size() >= 2 && token[0] == U'0' && (token[1] == U'x' || token[1] == U'X')) {
        return true;
    }
    if (token.size() >= 2 && token[0] == U'\\' && (token[1] == U'u' || token[1] == U'U')) {
        return true;
    }
    if (token.size() >= 4 && (token[0] == U'A' || token[0] == U'a') && (token[1] == U'L' || token[1] == U'l') &&
        (token[2] == U'T' || token[2] == U't') && token[3] == U'+') {
        return true;
    }
    return token.size() == 4 && token[0] == U'0' && AllDigits(token);
}

bool Unquote(std::u32string_view text, std::u32string& out) {
    if (text.size() < 2) {
        return false;
    }
    const char32_t q = text.front();
    if ((q != U'"' && q != U'\'') || text.back() != q) {
        return false;
    }
    out.assign(text.substr(1, text.size() - 2));
    return true;
}

bool NeedsQuotes(std::u32string_view text) {
    if (text.empty()) {
        return true;
    }
    if (text.front() == U' ' || text.front() == U'\t' || text.back() == U' ' || text.back() == U'\t') {
        return true;
    }
    if (text.front() == U'"' || text.front() == U'\'' || text.back() == U'"' || text.back() == U'\'') {
        return true;
    }
    return text.find(U'=') != std::u32string_view::npos;
}

std::u32string QuoteIfNeeded(std::u32string_view text) {
    if (!NeedsQuotes(text)) {
        return std::u32string(text);
    }
    const bool has_double = text.find(U'"') != std::u32string_view::npos;
    const bool has_single = text.find(U'\'') != std::u32string_view::npos;
    const char32_t q = (has_double && !has_single) ? U'\'' : U'"';
    std::u32string out;
    out.push_back(q);
    out.append(text);
    out.push_back(q);
    return out;
}

// First = that is not inside a quoted left side.
size_t ReplacementSplit(std::u32string_view line) {
    if (!line.empty() && (line.front() == U'"' || line.front() == U'\'')) {
        const char32_t q = line.front();
        for (size_t i = 1; i < line.size(); ++i) {
            if (line[i] == q) {
                const size_t eq = line.find(U'=', i + 1);
                return eq;
            }
        }
        return std::u32string_view::npos;
    }
    return line.find(U'=');
}

bool ParseReplacementSide(std::u32string_view raw, bool left, std::u32string& out, std::string& error) {
    std::u32string text = left ? Trim(raw) : std::u32string(raw);
    if (!left) {
        // One leading space after = is ignored, so "-> = ->" stays readable.
        // Further spaces are kept only inside quotes.
        size_t b = 0;
        while (b < text.size() && (text[b] == U' ' || text[b] == U'\t')) {
            ++b;
        }
        size_t e = text.size();
        while (e > b && (text[e - 1] == U' ' || text[e - 1] == U'\t')) {
            --e;
        }
        const std::u32string trimmed = text.substr(b, e - b);
        std::u32string quoted;
        if (Unquote(trimmed, quoted)) {
            out = std::move(quoted);
            return true;
        }
        out = trimmed;
        return true;
    }
    if (text.empty()) {
        error = "the Replace side is empty";
        return false;
    }
    std::u32string quoted;
    if (Unquote(text, quoted)) {
        if (quoted.empty()) {
            error = "the Replace side is empty";
            return false;
        }
        out = std::move(quoted);
        return true;
    }
    // Several codes, separated by spaces: U+2192 U+2192
    // This comes before the single-code check, because a line that starts
    // with U+ would otherwise be read as one code and rejected.
    if (text.find_first_of(U" \t") != std::u32string::npos) {
        std::u32string joined;
        size_t i = 0;
        bool all_codes = true;
        while (i < text.size()) {
            while (i < text.size() && (text[i] == U' ' || text[i] == U'\t')) {
                ++i;
            }
            if (i >= text.size()) {
                break;
            }
            size_t j = i;
            while (j < text.size() && text[j] != U' ' && text[j] != U'\t') {
                ++j;
            }
            const std::u32string_view token = std::u32string_view(text).substr(i, j - i);
            if (!LooksLikeCodeToken(token)) {
                all_codes = false;
                break;
            }
            std::string why;
            auto cp = ParseWhitelistToken(token, why);
            if (!cp) {
                error = why;
                return false;
            }
            joined.push_back(*cp);
            i = j;
        }
        if (all_codes && !joined.empty()) {
            out = std::move(joined);
            return true;
        }
    }
    if (LooksLikeCodeToken(text)) {
        auto cp = ParseWhitelistToken(text, error);
        if (!cp) {
            return false;
        }
        out.assign(1, *cp);
        return true;
    }
    out = std::move(text);
    return true;
}

bool ParseReplacementLine(std::u32string_view raw, ReplacementRule& rule, std::string& error) {
    error.clear();
    const std::u32string line = Trim(raw);
    const size_t eq = ReplacementSplit(line);
    if (eq == std::u32string::npos) {
        error = "expected Replace=With";
        return false;
    }
    ReplacementRule parsed;
    if (!ParseReplacementSide(std::u32string_view(line).substr(0, eq), true, parsed.replace, error)) {
        return false;
    }
    if (parsed.replace.size() > 64) {
        error = "Replace is longer than 64 characters";
        return false;
    }
    if (!ParseReplacementSide(std::u32string_view(line).substr(eq + 1), false, parsed.with, error)) {
        return false;
    }
    if (parsed.with.size() > 256) {
        error = "With is longer than 256 characters";
        return false;
    }
    rule = std::move(parsed);
    return true;
}

std::u32string FormatReplacementLine(const ReplacementRule& rule) {
    return QuoteIfNeeded(rule.replace) + U"=" + QuoteIfNeeded(rule.with);
}

std::optional<char32_t> ParseWhitelistToken(std::u32string_view raw, std::string& error) {
    const std::u32string token = Trim(raw);
    if (token.empty()) {
        error = "the line is empty";
        return std::nullopt;
    }

    auto fail_code = [&](const char* why) -> std::optional<char32_t> {
        error = why;
        return std::nullopt;
    };

    if (token.size() >= 2 && (token[0] == U'U' || token[0] == U'u') && token[1] == U'+') {
        char32_t cp = 0;
        if (!ParseHexDigits(std::u32string_view(token).substr(2), cp)) {
            return fail_code("Unicode code is not a usable hex value. Example: U+2014");
        }
        return cp;
    }
    if (token.size() >= 2 && token[0] == U'0' && (token[1] == U'x' || token[1] == U'X')) {
        char32_t cp = 0;
        if (!ParseHexDigits(std::u32string_view(token).substr(2), cp)) {
            return fail_code("Unicode code is not a usable hex value. Example: U+2014");
        }
        return cp;
    }
    if (token.size() >= 2 && token[0] == U'\\' && (token[1] == U'u' || token[1] == U'U')) {
        char32_t cp = 0;
        if (!ParseHexDigits(std::u32string_view(token).substr(2), cp)) {
            return fail_code("Unicode code is not a usable hex value. Example: U+2014");
        }
        return cp;
    }

    std::u32string alt = token;
    if (alt.size() >= 4 && (alt[0] == U'A' || alt[0] == U'a') && (alt[1] == U'L' || alt[1] == U'l') &&
        (alt[2] == U'T' || alt[2] == U't') && alt[3] == U'+') {
        alt = Trim(std::u32string_view(alt).substr(4));
        if (!AllDigits(alt) || alt.size() != 4 || alt[0] != U'0') {
            return fail_code(
                "write a Windows Alt code as four digits with a leading zero, for example Alt+0151");
        }
    }
    if (alt.size() == 4 && alt[0] == U'0' && AllDigits(alt)) {
        unsigned value = 0;
        for (char32_t c : alt) {
            value = value * 10u + static_cast<unsigned>(c - U'0');
        }
        if (value > 255) {
            return fail_code("Windows Alt codes run from 0000 to 0255. 0151 is an em dash.");
        }
        return Cp1252ToCodePoint(value);
    }

    if (token.size() == 3 && (token[0] == U'\'' || token[0] == U'"') && token[2] == token[0]) {
        return token[1];
    }
    if (token.size() == 1) {
        return token[0];
    }
    return fail_code(
        "not a character, a Unicode code such as U+2014, or a Windows Alt code such as 0151");
}

std::string DefaultIniText() {
    std::string s;
    s += "\xEF\xBB\xBF";
    s += "; SaniPaste\r\n";
    s += "; PrimeCrew Software\r\n";
    s += ";\r\n";
    s += "; This file sits next to SaniPaste.exe. SaniPaste reads it when you\r\n";
    s += "; check the clipboard or open Settings. It does not use the registry.\r\n";
    s += ";\r\n";
    s += "; Lines that start with ; or # are comments. Edit this file in Notepad.\r\n";
    s += "; Save it as UTF-8 if you type a character that is not on the keyboard.\r\n";
    s += "\r\n";
    s += "[Settings]\r\n";
    s += "\r\n";
    s += "; ReplaceTypographic\r\n";
    s += ";   When you copy a cleaned clipboard, also turn typographic punctuation\r\n";
    s += ";   into plain ASCII. Curly quotes become straight quotes, dashes become\r\n";
    s += ";   hyphens, and an ellipsis becomes three dots.\r\n";
    s += ";   The check window starts from this value, and you can change it there\r\n";
    s += ";   for a single clean without saving.\r\n";
    s += ";   1 = yes, 0 = no. Also accepted: true/false, yes/no, on/off.\r\n";
    s += "ReplaceTypographic=0\r\n";
    s += "\r\n";
    s += "; StripMarkdown\r\n";
    s += ";   When you copy a cleaned clipboard, also remove leftover markdown\r\n";
    s += ";   such as **bold**, headings, and list markers. The words stay.\r\n";
    s += ";   The check window starts from this value, and you can change it there\r\n";
    s += ";   for a single clean without saving.\r\n";
    s += ";   1 = yes, 0 = no.\r\n";
    s += "StripMarkdown=0\r\n";
    s += "\r\n";
    s += "; Theme\r\n";
    s += ";   System follows the Windows app theme (AppsUseLightTheme).\r\n";
    s += ";   Light and Dark keep that look even if Windows changes.\r\n";
    s += ";   System, Light, or Dark. The default is System.\r\n";
    s += "Theme=System\r\n";
    s += "\r\n";
    s += "; ApplyReplacements\r\n";
    s += ";   When you copy a cleaned clipboard, also apply the [Replacements]\r\n";
    s += ";   rules, such as turning an arrow into ASCII. The check window starts\r\n";
    s += ";   from this value, and you can change it there for a single clean.\r\n";
    s += ";   1 = yes, 0 = no. The default is 1.\r\n";
    s += "ApplyReplacements=1\r\n";
    s += "\r\n";
    s += "[Replacements]\r\n";
    s += "\r\n";
    s += "; One rule per line: Replace=With\r\n";
    s += "; The left side may be the characters themselves, or a code such as\r\n";
    s += "; U+2192, 0x2192, \\u2192, or a Windows Alt code such as 0151.\r\n";
    s += "; The right side is the replacement text. Leave it empty to delete.\r\n";
    s += "; Quote a side to keep leading or trailing spaces: \" -> \"\r\n";
    s += "; An empty [Replacements] section means no custom rules. If the section\r\n";
    s += "; is missing, SaniPaste uses the built-in arrows and math symbols until\r\n";
    s += "; Settings saves this section.\r\n";
    s += "\r\n";
    for (const ReplacementRule& rule : DefaultReplacements()) {
        s += Utf32ToUtf8(FormatReplacementLine(rule));
        s += "\r\n";
    }
    s += "\r\n";
    s += "[Whitelist]\r\n";
    s += "\r\n";
    s += "; Characters listed here are left alone. They are not flagged, and\r\n";
    s += "; cleaning does not change them. Put one entry on each line.\r\n";
    s += ";\r\n";
    s += "; Three forms work:\r\n";
    s += ";\r\n";
    s += ";   the character itself\r\n";
    s += ";   a Unicode code, such as U+2014   (0x2014 and \\u2014 also work)\r\n";
    s += ";   a Windows Alt code: four digits with a leading zero, such as 0149\r\n";
    s += ";     Alt+0149 is the same thing. These are the Alt+0xxx codes from\r\n";
    s += ";     Windows-1252. They are not Unicode values.\r\n";
    s += ";       0149  bullet\r\n";
    s += ";       0151  em dash\r\n";
    s += ";       0152  small tilde\r\n";
    s += ";\r\n";
    s += "; The whitelist starts empty. The lines below are examples. They are\r\n";
    s += "; comments, so they do nothing until you remove the semicolon.\r\n";
    s += "\r\n";
    s += "; U+2014\r\n";
    s += "; ";
    s += Utf32ToUtf8(std::u32string(1, static_cast<char32_t>(0x2014)));
    s += "\r\n";
    s += "; 0149\r\n";
    s += "; 0151\r\n";
    s += "; 0152\r\n";
    s += "; U+00A0\r\n";
    s += "; 0160\r\n";
    return s;
}

Config ParseConfigBytes(std::string_view bytes) {
    Config cfg;
    if (Trim(std::u32string()).empty() && bytes.empty()) {
        cfg.warnings.push_back("sanipaste.ini is empty. Using defaults and an empty whitelist.");
        cfg.replacements = DefaultReplacements();
        return cfg;
    }
    std::string decode_warning;
    std::u32string text = DecodeBytes(bytes, decode_warning);
    if (!decode_warning.empty()) {
        cfg.warnings.push_back(decode_warning);
    }
    if (!text.empty() && text[0] == 0xFEFF) {
        text.erase(text.begin());
    }
    bool any_content = false;
    for (char32_t c : text) {
        if (c != U' ' && c != U'\t' && c != U'\r' && c != U'\n') {
            any_content = true;
            break;
        }
    }
    if (!any_content) {
        cfg.warnings.push_back("sanipaste.ini is empty. Using defaults and an empty whitelist.");
        cfg.replacements = DefaultReplacements();
        return cfg;
    }

    const std::vector<std::u32string> lines = SplitLines(text);
    std::u32string section;
    bool in_settings = false;
    bool in_whitelist = false;
    bool in_replacements = false;
    bool saw_replacements = false;
    int warnings_left = 40;

    auto warn = [&](size_t line_no, const std::string& message) {
        if (warnings_left <= 0) {
            return;
        }
        --warnings_left;
        cfg.warnings.push_back("Line " + std::to_string(line_no) + ": " + message);
    };

    for (size_t idx = 0; idx < lines.size(); ++idx) {
        const size_t line_no = idx + 1;
        std::u32string trimmed = Trim(lines[idx]);
        if (!trimmed.empty() && trimmed[0] == 0xFEFF) {
            trimmed.erase(trimmed.begin());
            trimmed = Trim(trimmed);
        }
        if (trimmed.empty() || IsComment(trimmed)) {
            continue;
        }
        std::u32string header;
        if (ParseHeader(trimmed, header)) {
            section = header;
            in_settings = section == U"settings";
            in_whitelist = section == U"whitelist";
            in_replacements = section == U"replacements";
            if (in_replacements) {
                saw_replacements = true;
            }
            if (!in_settings && !in_whitelist && !in_replacements) {
                warn(line_no, "skipping unknown section [" + Utf32ToUtf8(trimmed.substr(1, trimmed.size() - 2)) + "].");
            }
            continue;
        }
        if (in_replacements) {
            if (cfg.replacements.size() >= 200) {
                warn(line_no, "only the first 200 replacement rules are used.");
                continue;
            }
            ReplacementRule rule;
            std::string why;
            if (!ParseReplacementLine(trimmed, rule, why)) {
                warn(line_no, "replacement rule " + why + ".");
                continue;
            }
            bool duplicate = false;
            for (const ReplacementRule& existing : cfg.replacements) {
                if (existing.replace == rule.replace) {
                    duplicate = true;
                    break;
                }
            }
            if (duplicate) {
                warn(line_no, "duplicate Replace text. The first rule is kept.");
                continue;
            }
            cfg.replacements.push_back(std::move(rule));
            continue;
        }
        if (in_whitelist) {
            std::u32string token = trimmed;
            const auto space = token.find_first_of(U" \t");
            if (space != std::u32string::npos) {
                const std::u32string rest = Trim(std::u32string_view(token).substr(space));
                token = token.substr(0, space);
                if (!rest.empty() && rest[0] != U';' && rest[0] != U'#') {
                    warn(line_no, "put one character or code on each whitelist line.");
                    continue;
                }
            }
            std::string why;
            auto cp = ParseWhitelistToken(token, why);
            if (!cp) {
                warn(line_no, "whitelist entry '" + Utf32ToUtf8(token) + "' " + why + ".");
                continue;
            }
            cfg.whitelist.push_back(*cp);
            continue;
        }
        if (in_settings || section.empty()) {
            const auto eq = trimmed.find(U'=');
            if (eq == std::u32string::npos) {
                if (section.empty()) {
                    warn(line_no, "expected [Settings] or [Whitelist].");
                } else {
                    warn(line_no, "expected name=value in [Settings].");
                }
                continue;
            }
            const std::u32string key = Trim(std::u32string_view(trimmed).substr(0, eq));
            const std::u32string value = FirstToken(Trim(std::u32string_view(trimmed).substr(eq + 1)));
            const auto flag = ParseBoolToken(value);
            if (EqualsIgnoreCase(key, U"ReplaceTypographic")) {
                if (!flag) {
                    warn(line_no, "ReplaceTypographic should be 1 or 0.");
                } else {
                    cfg.replace_typographic = *flag;
                }
            } else if (EqualsIgnoreCase(key, U"StripMarkdown")) {
                if (!flag) {
                    warn(line_no, "StripMarkdown should be 1 or 0.");
                } else {
                    cfg.strip_markdown = *flag;
                }
            } else if (EqualsIgnoreCase(key, U"Theme")) {
                const auto theme = ParseThemeToken(value);
                if (!theme) {
                    warn(line_no, "Theme should be System, Light, or Dark.");
                } else {
                    cfg.theme = *theme;
                }
            } else if (EqualsIgnoreCase(key, U"ApplyReplacements")) {
                if (!flag) {
                    warn(line_no, "ApplyReplacements should be 1 or 0.");
                } else {
                    cfg.apply_replacements = *flag;
                }
            } else if (in_settings) {
                warn(line_no, "unknown setting '" + Utf32ToUtf8(key) + "'.");
            } else {
                warn(line_no, "expected [Settings] or [Whitelist].");
            }
            continue;
        }
        warn(line_no, "this line is not in [Settings], [Replacements], or [Whitelist].");
    }

    std::sort(cfg.whitelist.begin(), cfg.whitelist.end());
    cfg.whitelist.erase(std::unique(cfg.whitelist.begin(), cfg.whitelist.end()), cfg.whitelist.end());
    if (saw_replacements) {
        cfg.replacements_from_file = true;
    } else {
        cfg.replacements = DefaultReplacements();
        cfg.replacements_from_file = false;
    }
    return cfg;
}

Config LoadConfig(const std::filesystem::path& path, std::string& error) {
    error.clear();
    std::string bytes;
    const ReadKind kind = ReadBinary(path, bytes, error);
    if (kind == ReadKind::NotFound) {
        error = "sanipaste.ini was not found.";
        Config cfg;
        cfg.warnings.push_back(error);
        cfg.replacements = DefaultReplacements();
        return cfg;
    }
    if (kind != ReadKind::Ok) {
        Config cfg;
        cfg.warnings.push_back(error.empty() ? "Could not read sanipaste.ini." : error);
        if (error.empty()) {
            error = cfg.warnings.back();
        }
        cfg.replacements = DefaultReplacements();
        return cfg;
    }
    return ParseConfigBytes(bytes);
}

Config LoadOrCreateConfig(const std::filesystem::path& path, std::string& error) {
    error.clear();
    std::string bytes;
    const ReadKind kind = ReadBinary(path, bytes, error);
    if (kind == ReadKind::NotFound) {
        const std::string fresh = DefaultIniText();
        if (!WriteBinary(path, fresh, error)) {
            Config cfg;
            cfg.warnings.push_back(error);
            cfg.replacements = DefaultReplacements();
            return cfg;
        }
        error.clear();
        return ParseConfigBytes(fresh);
    }
    if (kind != ReadKind::Ok) {
        Config cfg;
        cfg.warnings.push_back(error.empty() ? "Could not read sanipaste.ini." : error);
        if (error.empty()) {
            error = cfg.warnings.back();
        }
        cfg.replacements = DefaultReplacements();
        return cfg;
    }
    return ParseConfigBytes(bytes);
}

const char* ThemeName(ThemeChoice theme) {
    switch (theme) {
        case ThemeChoice::Light:
            return "Light";
        case ThemeChoice::Dark:
            return "Dark";
        case ThemeChoice::System:
            break;
    }
    return "System";
}

bool SaveSettings(const std::filesystem::path& path,
                  bool replace_typographic,
                  bool strip_markdown,
                  bool apply_replacements,
                  ThemeChoice theme,
                  const std::vector<ReplacementRule>& replacements,
                  std::string& error) {
    error.clear();
    std::string bytes;
    const ReadKind kind = ReadBinary(path, bytes, error);
    if (kind == ReadKind::NotFound) {
        bytes = DefaultIniText();
        error.clear();
    } else if (kind != ReadKind::Ok) {
        if (error.empty()) {
            error = "Could not read sanipaste.ini.";
        }
        return false;
    }

    std::string ignored;
    std::u32string text = DecodeBytes(bytes, ignored);
    if (!text.empty() && text[0] == 0xFEFF) {
        text.erase(text.begin());
    }
    std::vector<std::u32string> lines = SplitLines(text);

    bool in_settings = false;
    bool have_section = false;
    size_t header_index = 0;
    bool found_typo = false;
    bool found_md = false;
    bool found_theme = false;
    bool found_apply = false;
    const std::u32string typo_value = replace_typographic ? U"1" : U"0";
    const std::u32string md_value = strip_markdown ? U"1" : U"0";
    const std::u32string apply_value = apply_replacements ? U"1" : U"0";
    const std::u32string theme_value = Utf8ToUtf32(ThemeName(theme));

    for (size_t idx = 0; idx < lines.size(); ++idx) {
        const std::u32string trimmed = Trim(lines[idx]);
        if (trimmed.empty() || IsComment(trimmed)) {
            continue;
        }
        std::u32string header;
        if (ParseHeader(trimmed, header)) {
            in_settings = header == U"settings";
            if (in_settings) {
                have_section = true;
                header_index = idx;
            }
            continue;
        }
        if (!in_settings) {
            continue;
        }
        if (UpdateKeyLine(lines[idx], U"ReplaceTypographic", typo_value)) {
            found_typo = true;
        } else if (UpdateKeyLine(lines[idx], U"StripMarkdown", md_value)) {
            found_md = true;
        } else if (UpdateKeyLine(lines[idx], U"Theme", theme_value)) {
            found_theme = true;
        } else if (UpdateKeyLine(lines[idx], U"ApplyReplacements", apply_value)) {
            found_apply = true;
        }
    }

    size_t insert_at = lines.size();
    if (have_section) {
        for (size_t idx = header_index + 1; idx < lines.size(); ++idx) {
            const std::u32string trimmed = Trim(lines[idx]);
            std::u32string header;
            if (!trimmed.empty() && !IsComment(trimmed) && ParseHeader(trimmed, header)) {
                insert_at = idx;
                break;
            }
        }
    } else {
        if (!lines.empty() && !Trim(lines.back()).empty()) {
            lines.push_back(U"");
        }
        lines.push_back(U"[Settings]");
        insert_at = lines.size();
    }
    if (!found_typo) {
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insert_at), U"ReplaceTypographic=" + typo_value);
        ++insert_at;
    }
    if (!found_md) {
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insert_at), U"StripMarkdown=" + md_value);
        ++insert_at;
    }
    if (!found_theme) {
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insert_at), U"Theme=" + theme_value);
        ++insert_at;
    }
    if (!found_apply) {
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(insert_at), U"ApplyReplacements=" + apply_value);
    }

    // Rewrite the rule lines in [Replacements]. Comments and blank lines stay.
    // A missing section is added, which is how an upgraded v1.0.0 file is seeded.
    bool in_repl = false;
    bool have_repl = false;
    size_t repl_header = 0;
    std::vector<std::u32string> kept;
    kept.reserve(lines.size() + replacements.size() + 4);
    for (size_t idx = 0; idx < lines.size(); ++idx) {
        const std::u32string trimmed = Trim(lines[idx]);
        std::u32string header;
        if (!trimmed.empty() && !IsComment(trimmed) && ParseHeader(trimmed, header)) {
            if (in_repl) {
                for (const ReplacementRule& rule : replacements) {
                    kept.push_back(FormatReplacementLine(rule));
                }
                in_repl = false;
            }
            in_repl = header == U"replacements";
            if (in_repl) {
                have_repl = true;
                repl_header = kept.size();
            }
            kept.push_back(lines[idx]);
            continue;
        }
        if (in_repl && !trimmed.empty() && !IsComment(trimmed)) {
            continue;
        }
        kept.push_back(lines[idx]);
    }
    if (in_repl) {
        for (const ReplacementRule& rule : replacements) {
            kept.push_back(FormatReplacementLine(rule));
        }
    }
    if (!have_repl) {
        if (!kept.empty() && !Trim(kept.back()).empty()) {
            kept.push_back(U"");
        }
        kept.push_back(U"[Replacements]");
        kept.push_back(U"");
        kept.push_back(U"; One rule per line: Replace=With. An empty section means no custom rules.");
        for (const ReplacementRule& rule : replacements) {
            kept.push_back(FormatReplacementLine(rule));
        }
    }
    (void)repl_header;

    return WriteBinary(path, JoinLines(kept), error);
}

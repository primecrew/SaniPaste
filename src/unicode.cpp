#include "unicode.h"

#include <cstdio>
#include <string>

namespace {

void AppendUtf8(std::string& out, char32_t cp) {
    if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
        cp = 0xFFFD;
    }
    if (cp < 0x80) {
        out.push_back(static_cast<char>(cp));
    } else if (cp < 0x800) {
        out.push_back(static_cast<char>(0xC0 | (cp >> 6)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else if (cp < 0x10000) {
        out.push_back(static_cast<char>(0xE0 | (cp >> 12)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    } else {
        out.push_back(static_cast<char>(0xF0 | (cp >> 18)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 12) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | ((cp >> 6) & 0x3F)));
        out.push_back(static_cast<char>(0x80 | (cp & 0x3F)));
    }
}

}  // namespace

std::u32string Utf8ToUtf32(std::string_view utf8, bool* ok) {
    if (ok) {
        *ok = true;
    }
    std::u32string out;
    out.reserve(utf8.size());
    const auto* s = reinterpret_cast<const unsigned char*>(utf8.data());
    const size_t n = utf8.size();
    size_t i = 0;
    while (i < n) {
        const unsigned char c = s[i];
        if (c < 0x80) {
            out.push_back(c);
            ++i;
            continue;
        }
        int need = 0;
        char32_t cp = 0;
        if ((c & 0xE0) == 0xC0) {
            need = 2;
            cp = c & 0x1F;
        } else if ((c & 0xF0) == 0xE0) {
            need = 3;
            cp = c & 0x0F;
        } else if ((c & 0xF8) == 0xF0) {
            need = 4;
            cp = c & 0x07;
        } else {
            if (ok) {
                *ok = false;
            }
            out.push_back(0xFFFD);
            ++i;
            continue;
        }
        if (i + static_cast<size_t>(need) > n) {
            if (ok) {
                *ok = false;
            }
            out.push_back(0xFFFD);
            break;
        }
        bool bad = false;
        for (int k = 1; k < need; ++k) {
            if ((s[i + static_cast<size_t>(k)] & 0xC0) != 0x80) {
                bad = true;
                break;
            }
            cp = (cp << 6) | (s[i + static_cast<size_t>(k)] & 0x3F);
        }
        const bool overlong = (need == 2 && cp < 0x80) || (need == 3 && cp < 0x800) ||
                              (need == 4 && cp < 0x10000);
        if (bad || overlong || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            if (ok) {
                *ok = false;
            }
            out.push_back(0xFFFD);
            i += bad ? 1 : static_cast<size_t>(need);
            continue;
        }
        out.push_back(cp);
        i += static_cast<size_t>(need);
    }
    return out;
}

std::string Utf32ToUtf8(std::u32string_view text) {
    std::string out;
    out.reserve(text.size());
    for (char32_t cp : text) {
        AppendUtf8(out, cp);
    }
    return out;
}

std::u32string Utf16ToUtf32(std::u16string_view utf16) {
    std::u32string out;
    out.reserve(utf16.size());
    for (size_t i = 0; i < utf16.size(); ++i) {
        const char16_t cu = utf16[i];
        if (cu >= 0xD800 && cu <= 0xDBFF) {
            if (i + 1 < utf16.size()) {
                const char16_t low = utf16[i + 1];
                if (low >= 0xDC00 && low <= 0xDFFF) {
                    const char32_t cp = 0x10000 +
                                        ((static_cast<char32_t>(cu - 0xD800) << 10) |
                                         static_cast<char32_t>(low - 0xDC00));
                    out.push_back(cp);
                    ++i;
                    continue;
                }
            }
            out.push_back(0xFFFD);
        } else if (cu >= 0xDC00 && cu <= 0xDFFF) {
            out.push_back(0xFFFD);
        } else {
            out.push_back(cu);
        }
    }
    return out;
}

std::u16string Utf32ToUtf16(std::u32string_view text) {
    std::u16string out;
    out.reserve(text.size());
    for (char32_t cp : text) {
        if (cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) {
            cp = 0xFFFD;
        }
        if (cp < 0x10000) {
            out.push_back(static_cast<char16_t>(cp));
        } else {
            cp -= 0x10000;
            out.push_back(static_cast<char16_t>(0xD800 + (cp >> 10)));
            out.push_back(static_cast<char16_t>(0xDC00 + (cp & 0x3FF)));
        }
    }
    return out;
}

char32_t Cp1252ToCodePoint(unsigned byte) {
    // Bytes 0x80-0x9F differ from Unicode. Five of them are undefined in
    // Windows-1252; those map to the corresponding C1 controls.
    static const char32_t kSpecial[32] = {
        0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
        0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
        0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
        0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
    if (byte > 255) {
        return 0xFFFD;
    }
    if (byte >= 0x80 && byte <= 0x9F) {
        return kSpecial[byte - 0x80];
    }
    return static_cast<char32_t>(byte);
}

std::string FormatCodePoint(char32_t cp) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "U+%04X", static_cast<unsigned>(cp));
    return buf;
}

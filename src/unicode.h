#pragma once

#include <cstdint>
#include <string>
#include <string_view>

// Conversions used by the checker and by sanipaste.ini.
// Invalid sequences become U+FFFD. When ok is non-null, it is set false if
// the input was not well-formed.

std::u32string Utf8ToUtf32(std::string_view utf8, bool* ok = nullptr);
std::string Utf32ToUtf8(std::u32string_view text);

std::u32string Utf16ToUtf32(std::u16string_view utf16);
std::u16string Utf32ToUtf16(std::u32string_view text);

// Windows Alt+0xxx codes use Windows-1252, not the Unicode scalar of the
// same number. Alt+0151 is U+2014, not U+0151.
char32_t Cp1252ToCodePoint(unsigned byte);

std::string FormatCodePoint(char32_t cp);

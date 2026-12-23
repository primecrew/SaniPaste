#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// sanipaste.ini, next to the executable. SaniPaste keeps every setting here
// and does not write the registry.

enum class ThemeChoice {
    System,
    Light,
    Dark
};

struct Config {
    bool replace_typographic = false;
    bool strip_markdown = false;
    ThemeChoice theme = ThemeChoice::System;
    std::vector<char32_t> whitelist;  // sorted, unique
    std::vector<std::string> warnings;
};

const char* ThemeName(ThemeChoice theme);

// UTF-8 with a leading BOM, CRLF line endings, and commented whitelist examples.
std::string DefaultIniText();

Config ParseConfigBytes(std::string_view bytes);

// Reads an existing file. On failure, error is set and the returned config
// is defaults plus that warning.
Config LoadConfig(const std::filesystem::path& path, std::string& error);

// Reads the file, or writes DefaultIniText() when the file is missing.
Config LoadOrCreateConfig(const std::filesystem::path& path, std::string& error);

// Updates ReplaceTypographic and StripMarkdown. Comments, the whitelist, and
// every other line are kept. The file is written as UTF-8 with a BOM.
bool SaveSettings(const std::filesystem::path& path,
                  bool replace_typographic,
                  bool strip_markdown,
                  ThemeChoice theme,
                  std::string& error);

// One whitelist token: the character itself, U+2014 / 0x2014 / \u2014, or a
// Windows Alt code such as 0149, 0151, 0152, or Alt+0151.
std::optional<char32_t> ParseWhitelistToken(std::u32string_view token, std::string& error);

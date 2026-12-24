#pragma once

#include "analyze.h"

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

struct ReplacementRule;

struct Config {
    bool replace_typographic = false;
    bool strip_markdown = false;
    bool apply_replacements = true;
    ThemeChoice theme = ThemeChoice::System;
    std::vector<char32_t> whitelist;  // sorted, unique
    std::vector<ReplacementRule> replacements;
    // False when [Replacements] is absent, so an upgraded v1.0.0 file uses
    // the built-in rules until Settings saves the section.
    bool replacements_from_file = false;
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

// Updates the cleaning defaults, ApplyReplacements, Theme, and [Replacements].
// Comments, the whitelist, and other lines are kept. The file is written as
// UTF-8 with a BOM. A missing [Replacements] section is added.
bool SaveSettings(const std::filesystem::path& path,
                  bool replace_typographic,
                  bool strip_markdown,
                  bool apply_replacements,
                  ThemeChoice theme,
                  const std::vector<ReplacementRule>& replacements,
                  std::string& error);

// One [Replacements] line: Replace=With. The left side may be literal text,
// a quoted string, or a Unicode / Alt code. The right side is literal, or
// quoted to keep spaces. An empty right side deletes the match.
bool ParseReplacementLine(std::u32string_view line, ReplacementRule& rule, std::string& error);

// The line Settings writes for one rule.
std::u32string FormatReplacementLine(const ReplacementRule& rule);

// One whitelist token: the character itself, U+2014 / 0x2014 / \u2014, or a
// Windows Alt code such as 0149, 0151, 0152, or Alt+0151.
std::optional<char32_t> ParseWhitelistToken(std::u32string_view token, std::string& error);

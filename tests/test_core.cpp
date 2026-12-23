#include "analyze.h"
#include "config.h"
#include "unicode.h"

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>

#ifdef _WIN32
#include <process.h>
#else
#include <unistd.h>
#endif

namespace fs = std::filesystem;

namespace {

int g_failed = 0;

void Fail(const char* file, int line, const std::string& message) {
    std::cerr << "FAIL " << file << ":" << line << ": " << message << "\n";
    ++g_failed;
}

#define CHECK(cond)                                      \
    do {                                                 \
        if (!(cond)) {                                   \
            Fail(__FILE__, __LINE__, #cond);            \
        }                                                \
    } while (0)

#define CHECK_MSG(cond, msg)                             \
    do {                                                 \
        if (!(cond)) {                                   \
            Fail(__FILE__, __LINE__, msg);              \
        }                                                \
    } while (0)

std::u32string U8(const char* ascii) {
    return Utf8ToUtf32(ascii);
}

std::u32string Ch(char32_t cp) {
    return std::u32string(1, cp);
}

std::u32string operator+(std::u32string a, char32_t cp) {
    a.push_back(cp);
    return a;
}

void ExpectText(const std::u32string& got, const std::u32string& want, const char* what) {
    if (got != want) {
        Fail(__FILE__, __LINE__,
             std::string(what) + "\n  got:  " + Utf32ToUtf8(got) + "\n  want: " + Utf32ToUtf8(want));
    }
}

bool HasFinding(const Analysis& analysis, IssueKind kind, char32_t cp) {
    for (const Finding& f : analysis.findings) {
        if (f.kind == kind && f.codepoint == cp) {
            return true;
        }
    }
    return false;
}

bool HasName(const Analysis& analysis, const char* name) {
    for (const Finding& f : analysis.findings) {
        if (f.name == name) {
            return true;
        }
    }
    return false;
}

int CountKind(const Analysis& analysis, IssueKind kind) {
    int n = 0;
    for (const Finding& f : analysis.findings) {
        if (f.kind == kind) {
            ++n;
        }
    }
    return n;
}

void TestUnicode() {
    CHECK(Utf8ToUtf32("\xC3\xA9") == Ch(0xE9));
    std::u32string hello = U8("hello ");
    hello.push_back(0x1F600);
    CHECK(Utf8ToUtf32(Utf32ToUtf8(hello)) == hello);
    CHECK(Utf16ToUtf32(Utf32ToUtf16(hello)) == hello);
    bool ok = true;
    Utf8ToUtf32("\xC0\x80", &ok);
    CHECK(!ok);

    CHECK(Cp1252ToCodePoint(149) == 0x2022);
    CHECK(Cp1252ToCodePoint(151) == 0x2014);
    CHECK(Cp1252ToCodePoint(152) == 0x02DC);
    CHECK(Cp1252ToCodePoint(160) == 0x00A0);
    CHECK(Cp1252ToCodePoint(0x41) == U'A');
    CHECK(FormatCodePoint(0x2014) == "U+2014");
    CHECK(FormatCodePoint(0x1F600) == "U+1F600");
}

void TestClasses() {
    const char32_t invisible[] = {0x0000, 0x0001, 0x0008, 0x000B, 0x000C, 0x001F, 0x007F, 0x0085,
                                  0x009F, 0x00AD, 0x034F, 0x061C, 0x180E, 0x200B, 0x200C, 0x200D,
                                  0x200E, 0x200F, 0x202A, 0x202E, 0x2060, 0x2061, 0x2064, 0x2066,
                                  0x2069, 0x206A, 0x206F, 0xFEFF, 0xFFF9, 0xFFFB, 0xE0001, 0xE0020,
                                  0xE007F};
    for (char32_t cp : invisible) {
        if (ClassifyChar(cp) != CharClass::Invisible) {
            Fail(__FILE__, __LINE__, "expected invisible " + FormatCodePoint(cp));
        }
    }
    CHECK(ClassifyChar(0x2028) == CharClass::LineSeparator);
    CHECK(ClassifyChar(0x2029) == CharClass::LineSeparator);

    const char32_t spaces[] = {0x00A0, 0x1680, 0x2000, 0x2001, 0x2002, 0x2003, 0x2004, 0x2005,
                               0x2006, 0x2007, 0x2008, 0x2009, 0x200A, 0x202F, 0x205F, 0x3000};
    for (char32_t cp : spaces) {
        if (ClassifyChar(cp) != CharClass::UnusualSpace) {
            Fail(__FILE__, __LINE__, "expected unusual space " + FormatCodePoint(cp));
        }
    }

    const char32_t typo[] = {0x2011, 0x2012, 0x2013, 0x2014, 0x2015, 0x2018, 0x2019, 0x201A,
                             0x201B, 0x201C, 0x201D, 0x201E, 0x201F, 0x2026};
    for (char32_t cp : typo) {
        if (ClassifyChar(cp) != CharClass::Typographic) {
            Fail(__FILE__, __LINE__, "expected typographic " + FormatCodePoint(cp));
        }
        CHECK(!TypographicAscii(cp).empty());
    }
    CHECK(TypographicAscii(0x2026) == U8("..."));
    CHECK(TypographicAscii(0x2014) == Ch(U'-'));
    CHECK(TypographicAscii(0x2019) == Ch(U'\''));
    CHECK(TypographicAscii(0x201C) == Ch(U'"'));

    const char32_t normal[] = {U' ', U'\t', U'\n', U'\r', U'-', U'\'', U'"', U'.', U'*', U'#',
                               0x2010, 0x2022, 0x02DC, 0x00AB, 0x00BB, 0xFE0F, 0x00E9, 0x1F600};
    for (char32_t cp : normal) {
        if (ClassifyChar(cp) != CharClass::Normal) {
            Fail(__FILE__, __LINE__, "expected normal " + FormatCodePoint(cp));
        }
    }
    CHECK(std::string(CharacterName(0x200B)) == "ZERO WIDTH SPACE");
    CHECK(std::string(CharacterName(0x2014)) == "EM DASH");
    CHECK(std::string(CharacterName(0xFEFF)) == "BYTE ORDER MARK");
    CHECK(std::string(CharacterName(0x202F)) == "NARROW NO-BREAK SPACE");
}

void TestPlainAndRichLookingText() {
    const std::vector<char32_t> none;
    const char* samples[] = {
        "Hello, world.",
        "Hello, world.\nSecond line.",
        "cafe",
        "2 * 3 + 4",
        "snake_case and __init__ and a_b_c",
        "#hashtag",
        ">= 3 and >5",
        "array[i](x)",
        "<b>bold</b>",
        "<html><body>Hello</body></html>",
        "{\\rtf1\\ansi hello}",
        "straight 'quotes' and \"doubles\" and - hyphen and ... dots",
        "bullet is fine \xE2\x80\xA2 and tilde \xCB\x9C",
    };
    // The last sample is built without embedding those bytes in a way that
    // depends on the source charset: do it from code points below.
    for (const char* sample : samples) {
        if (sample[0] == 'b' && sample[1] == 'u') {
            continue;
        }
        const Analysis analysis = AnalyzeText(U8(sample), none);
        if (!analysis.findings.empty()) {
            Fail(__FILE__, __LINE__, std::string("false positive in: ") + sample + " -> " + analysis.findings[0].name);
        }
        ExpectText(CleanText(U8(sample), {}, none), U8(sample), sample);
    }

    std::u32string mixed = U8("bullet ");
    mixed.push_back(0x2022);
    mixed += U8(" tilde ");
    mixed.push_back(0x02DC);
    mixed.push_back(0xFE0F);
    mixed.push_back(0x1F600);
    CHECK(AnalyzeText(mixed, none).findings.empty());
    ExpectText(CleanText(mixed, {true, true}, none), mixed, "emoji and bullet stay");

    std::u32string accent = Ch(0x00E9);
    ExpectText(CleanText(accent, {true, true}, none), accent, "accent");
}

void TestCharacters() {
    const std::vector<char32_t> none;
    std::u32string text = U8("a");
    text.push_back(0x200B);
    text.push_back(0x200D);
    text.push_back(0xFEFF);
    text += U8("b");
    const Analysis analysis = AnalyzeText(text, none);
    CHECK(HasFinding(analysis, IssueKind::Invisible, 0x200B));
    CHECK(HasFinding(analysis, IssueKind::Invisible, 0x200D));
    CHECK(HasFinding(analysis, IssueKind::Invisible, 0xFEFF));
    CHECK(CountKind(analysis, IssueKind::Invisible) == 3);
    ExpectText(CleanText(text, {}, none), U8("ab"), "remove invisible");

    std::u32string spaces = U8("a");
    spaces.push_back(0x00A0);
    spaces.push_back(0x202F);
    spaces.push_back(0x2003);
    spaces.push_back(0x3000);
    spaces += U8("b");
    const Analysis space_findings = AnalyzeText(spaces, none);
    CHECK(CountKind(space_findings, IssueKind::UnusualSpace) == 4);
    ExpectText(CleanText(spaces, {}, none), U8("a    b"), "spaces to ASCII");

    std::u32string dash = U8("a");
    dash.push_back(0x2014);
    dash += U8("b");
    CHECK(HasFinding(AnalyzeText(dash, none), IssueKind::Typographic, 0x2014));
    ExpectText(CleanText(dash, {}, none), dash, "em dash kept by default");
    ExpectText(CleanText(dash, {true, false}, none), U8("a-b"), "em dash becomes hyphen");

    std::u32string quotes = Ch(0x201C);
    quotes += U8("Hi");
    quotes.push_back(0x201D);
    quotes += U8(" ");
    quotes.push_back(0x2018);
    quotes += U8("ok");
    quotes.push_back(0x2019);
    quotes.push_back(0x2026);
    ExpectText(CleanText(quotes, {true, false}, none), U8("\"Hi\" 'ok'..."), "punctuation to ASCII");
    ExpectText(CleanText(quotes, {}, none), quotes, "punctuation kept when off");

    std::u32string controls = U8("a");
    controls.push_back(0x0001);
    controls.push_back(0x2028);
    controls += U8("b");
    CHECK(HasFinding(AnalyzeText(controls, none), IssueKind::Invisible, 0x0001));
    CHECK(HasFinding(AnalyzeText(controls, none), IssueKind::Invisible, 0x2028));
    ExpectText(CleanText(controls, {}, none), U8("a\nb"), "control removed, line separator kept as newline");

    text = U8("keep");
    text.push_back(0x00AD);
    ExpectText(CleanText(text, {}, none), U8("keep"), "soft hyphen");
}

void TestWhitelist() {
    const std::vector<char32_t> keep_dash = {0x2014};
    std::u32string dash = U8("a");
    dash.push_back(0x2014);
    dash += U8("b");
    CHECK(AnalyzeText(dash, keep_dash).findings.empty());
    ExpectText(CleanText(dash, {true, true}, keep_dash), dash, "whitelisted em dash stays");

    const std::vector<char32_t> keep_nbsp = {0x00A0};
    std::u32string heading = Ch(U'#');
    heading.push_back(0x00A0);
    heading += U8("Title");
    CHECK(!HasFinding(AnalyzeText(heading, keep_nbsp), IssueKind::UnusualSpace, 0x00A0));
    CHECK(HasName(AnalyzeText(heading, keep_nbsp), "Markdown heading"));
    ExpectText(CleanText(heading, {false, false}, keep_nbsp), heading, "whitelisted nbsp stays");
    ExpectText(CleanText(heading, {false, true}, keep_nbsp), U8("Title"), "heading still strips");

    std::u32string both = U8("**x");
    both.push_back(0x2014);
    both += U8("y**");
    const Analysis analysis = AnalyzeText(both, keep_dash);
    CHECK(!HasFinding(analysis, IssueKind::Typographic, 0x2014));
    CHECK(HasName(analysis, "Markdown bold"));
    ExpectText(CleanText(both, {true, true}, keep_dash), U8("x") + 0x2014 + U8("y"), "markers go, dash stays");
}

void TestMarkdown() {
    const std::vector<char32_t> none;
    const CleanOptions strip{false, true};

    CHECK(HasName(AnalyzeText(U8("**bold**"), none), "Markdown bold"));
    ExpectText(CleanText(U8("**bold**"), {}, none), U8("**bold**"), "markdown kept when off");
    ExpectText(CleanText(U8("**bold**"), strip, none), U8("bold"), "bold");
    ExpectText(CleanText(U8("***bold***"), strip, none), U8("bold"), "bold italic stars");
    ExpectText(CleanText(U8("*italic*"), strip, none), U8("italic"), "italic");
    ExpectText(CleanText(U8("__two words__"), strip, none), U8("two words"), "underscore bold");
    CHECK(!HasName(AnalyzeText(U8("__init__"), none), "Markdown bold"));
    CHECK(AnalyzeText(U8("snake_case"), none).findings.empty());
    ExpectText(CleanText(U8("**a *b* c**"), strip, none), U8("a b c"), "nested italic");
    ExpectText(CleanText(U8("~~gone~~"), strip, none), U8("gone"), "strike");
    ExpectText(CleanText(U8("`code`"), strip, none), U8("code"), "code");
    ExpectText(CleanText(U8("`**not**`"), strip, none), U8("**not**"), "code protects bold");
    CHECK(!HasName(AnalyzeText(U8("`**not**`"), none), "Markdown bold"));
    CHECK(HasName(AnalyzeText(U8("`**not**`"), none), "Markdown code"));

    ExpectText(CleanText(U8("# Title\n\nBody"), strip, none), U8("Title\n\nBody"), "heading");
    CHECK(!HasName(AnalyzeText(U8("#Title"), none), "Markdown heading"));
    ExpectText(CleanText(U8("- one\n- two\n"), strip, none), U8("one\ntwo\n"), "list");
    ExpectText(CleanText(U8("1. item\n"), strip, none), U8("item\n"), "numbered");
    ExpectText(CleanText(U8("> quoted\n"), strip, none), U8("quoted\n"), "blockquote");
    ExpectText(CleanText(U8("> # Title\n"), strip, none), U8("Title\n"), "quote and heading");
    ExpectText(CleanText(U8("> - item\n"), strip, none), U8("item\n"), "quote and list");
    ExpectText(CleanText(U8(">= 3\n"), strip, none), U8(">= 3\n"), "not a quote");
    CHECK(AnalyzeText(U8(">= 3"), none).findings.empty());

    ExpectText(CleanText(U8("a\n---\nb\n"), strip, none), U8("a\nb\n"), "rule");
    CHECK(HasName(AnalyzeText(U8("---"), none), "Markdown horizontal rule"));

    const std::u32string fenced = U8("```\n**bold**\n```\n");
    CHECK(HasName(AnalyzeText(fenced, none), "Markdown code fence"));
    CHECK(!HasName(AnalyzeText(fenced, none), "Markdown bold"));
    ExpectText(CleanText(fenced, strip, none), U8("**bold**\n"), "fence keeps inner markdown");

    std::u32string inside = U8("```\n");
    inside.push_back(0x200B);
    inside += U8("\n```\n");
    CHECK(HasFinding(AnalyzeText(inside, none), IssueKind::Invisible, 0x200B));
    ExpectText(CleanText(inside, strip, none), U8("\n"), "invisible inside a fence still goes");

    ExpectText(CleanText(U8("[docs](https://example.com)"), strip, none), U8("docs"), "link");
    ExpectText(CleanText(U8("![alt](https://example.com/a.png)"), strip, none), U8("alt"), "image");
    CHECK(AnalyzeText(U8("array[i](x)"), none).findings.empty());
    ExpectText(CleanText(U8("[**a**](http://x)"), strip, none), U8("a"), "bold inside link");

    std::u32string escaped = Ch(U'\\');
    escaped += U8("**bold**");
    CHECK(!HasName(AnalyzeText(escaped, none), "Markdown bold"));

    std::u32string mixed = U8("**Hello");
    mixed.push_back(0x200B);
    mixed += U8("** ");
    mixed.push_back(0x2014);
    mixed += U8(" world");
    const Analysis analysis = AnalyzeText(mixed, {});
    CHECK(HasFinding(analysis, IssueKind::Invisible, 0x200B));
    CHECK(HasFinding(analysis, IssueKind::Typographic, 0x2014));
    CHECK(HasName(analysis, "Markdown bold"));
    ExpectText(CleanText(mixed, {}, {}), U8("**Hello** ") + 0x2014 + U8(" world"), "only invisible");
    ExpectText(CleanText(mixed, {true, true}, {}), U8("Hello - world"), "full clean");
}

void TestDisplay() {
    std::u32string text = U8("a");
    text.push_back(0x200B);
    text.push_back(0x00A0);
    text.push_back(0x2014);
    const Analysis analysis = AnalyzeText(text, {});
    const DisplayText display = BuildDisplay(text, analysis.findings);
    const std::u32string shown = Utf16ToUtf32(display.text);
    CHECK(shown[0] == U'a');
    const std::u32string label = U8("[ZWSP]");
    CHECK(shown.substr(1, label.size()) == label);
    CHECK(shown[1 + label.size()] == 0x00B7);
    CHECK(shown.back() == 0x2014);

    bool saw_invisible = false;
    bool saw_space = false;
    bool saw_typo = false;
    for (const DisplayRange& range : display.ranges) {
        CHECK(range.end > range.start);
        CHECK(range.end <= display.text.size());
        if (range.kind == IssueKind::Invisible) {
            saw_invisible = true;
            CHECK(range.end - range.start == label.size());
        } else if (range.kind == IssueKind::UnusualSpace) {
            saw_space = true;
            CHECK(range.end - range.start == 1);
        } else if (range.kind == IssueKind::Typographic) {
            saw_typo = true;
        }
    }
    CHECK(saw_invisible && saw_space && saw_typo);

    const std::string described = DescribeFinding(analysis.findings[0]);
    CHECK(described.find("Position ") != std::string::npos);

    std::u32string emoji(1, 0x1F600);
    const DisplayText emoji_display = BuildDisplay(emoji, {});
    CHECK(Utf16ToUtf32(emoji_display.text) == emoji);
    CHECK(emoji_display.text.size() == 2);

    std::u32string with_nul = U8("a");
    with_nul.push_back(0);
    with_nul += U8("b");
    const Analysis flagged_nul = AnalyzeText(with_nul, {});
    CHECK(HasFinding(flagged_nul, IssueKind::Invisible, 0));
    const std::u32string flagged_shown = Utf16ToUtf32(BuildDisplay(with_nul, flagged_nul.findings).text);
    CHECK(flagged_shown == U8("a[NUL]b"));
    const Analysis kept_nul = AnalyzeText(with_nul, {0});
    CHECK(kept_nul.findings.empty());
    const DisplayText kept_display = BuildDisplay(with_nul, kept_nul.findings);
    CHECK(Utf16ToUtf32(kept_display.text) == U8("a[NUL]b"));
    CHECK(kept_display.text.find(u'\0') == std::u16string::npos);
}

void TestWhitelistTokens() {
    auto parse = [](const char* ascii) {
        std::string error;
        return ParseWhitelistToken(U8(ascii), error);
    };
    auto parse_cp = [](char32_t cp) {
        std::string error;
        return ParseWhitelistToken(Ch(cp), error);
    };
    CHECK(parse("U+2014") == 0x2014);
    CHECK(parse("u+2014") == 0x2014);
    CHECK(parse("0x2014") == 0x2014);
    CHECK(parse("\\u2014") == 0x2014);
    CHECK(parse("0149") == 0x2022);
    CHECK(parse("0151") == 0x2014);
    CHECK(parse("0152") == 0x02DC);
    CHECK(parse("0160") == 0x00A0);
    CHECK(parse("Alt+0151") == 0x2014);
    CHECK(parse("alt+0149") == 0x2022);
    CHECK(parse_cp(0x2014) == 0x2014);
    CHECK(parse("'X'") == U'X');

    std::string error;
    CHECK(!ParseWhitelistToken(U8("U+D800"), error));
    CHECK(!ParseWhitelistToken(U8("Alt+151"), error));
    CHECK(!ParseWhitelistToken(U8("hello"), error));
    CHECK(!ParseWhitelistToken(U8("0999"), error));
    CHECK(parse("0") == U'0');
}

void TestConfig() {
    const std::string ini = DefaultIniText();
    CHECK(ini.size() >= 3);
    CHECK(static_cast<unsigned char>(ini[0]) == 0xEF);
    CHECK(ini.find("\xE2\x80\x94") != std::string::npos);
    CHECK(ini.find("; 0149") != std::string::npos);
    CHECK(ini.find("; 0151") != std::string::npos);
    CHECK(ini.find("; 0152") != std::string::npos);
    CHECK(ini.find("\n0151") == std::string::npos);
    CHECK(ini.find("ReplaceTypographic=0") != std::string::npos);
    CHECK(ini.find("StripMarkdown=0") != std::string::npos);
    CHECK(ini.find("Theme=System") != std::string::npos);

    const Config defaults = ParseConfigBytes(ini);
    CHECK(defaults.warnings.empty());
    CHECK(!defaults.replace_typographic);
    CHECK(!defaults.strip_markdown);
    CHECK(defaults.theme == ThemeChoice::System);
    CHECK(defaults.whitelist.empty());

    const Config dark = ParseConfigBytes("[Settings]\nTheme=dark\n");
    CHECK(dark.theme == ThemeChoice::Dark);
    CHECK(dark.warnings.empty());
    const Config light = ParseConfigBytes("[Settings]\nTheme=LIGHT\n");
    CHECK(light.theme == ThemeChoice::Light);
    const Config bad_theme = ParseConfigBytes("[Settings]\nTheme=Blue\n");
    CHECK(bad_theme.theme == ThemeChoice::System);
    CHECK(!bad_theme.warnings.empty());

    const char* custom =
        "[Settings]\r\n"
        "ReplaceTypographic=yes ; keep me\r\n"
        "StripMarkdown=TRUE\r\n"
        "\r\n"
        "[Whitelist]\r\n"
        "; keep this comment\r\n"
        "U+2014\r\n"
        "0152\r\n"
        "U+2014\r\n"
        "not a code\r\n";
    const Config parsed = ParseConfigBytes(custom);
    CHECK(parsed.replace_typographic);
    CHECK(parsed.strip_markdown);
    CHECK(parsed.whitelist.size() == 2);
    CHECK(parsed.whitelist[0] == 0x02DC);
    CHECK(parsed.whitelist[1] == 0x2014);
    CHECK(!parsed.warnings.empty());

    const Config section_case = ParseConfigBytes("[SETTINGS]\nstripmarkdown=off\n[WHITELIST]\n0149\n");
    CHECK(!section_case.strip_markdown);
    CHECK(section_case.whitelist.size() == 1);
    CHECK(section_case.whitelist[0] == 0x2022);

    std::u16string body = Utf32ToUtf16(U8("[Whitelist]\r\n0151\r\n"));
    std::string utf16;
    utf16.push_back(static_cast<char>(0xFF));
    utf16.push_back(static_cast<char>(0xFE));
    for (char16_t cu : body) {
        utf16.push_back(static_cast<char>(cu & 0xFF));
        utf16.push_back(static_cast<char>((cu >> 8) & 0xFF));
    }
    const Config from_utf16 = ParseConfigBytes(utf16);
    CHECK(from_utf16.whitelist.size() == 1);
    CHECK(from_utf16.whitelist[0] == 0x2014);

#ifdef _WIN32
    const int pid = _getpid();
#else
    const int pid = static_cast<int>(getpid());
#endif
    const fs::path dir = fs::temp_directory_path() / ("sanipaste-tests-" + std::to_string(pid));
    std::error_code ec;
    fs::remove_all(dir, ec);
    fs::create_directories(dir);
    const fs::path path = dir / "sanipaste.ini";

    std::string error;
    Config created = LoadOrCreateConfig(path, error);
    CHECK(error.empty());
    CHECK(created.whitelist.empty());
    CHECK(fs::exists(path));

    std::string read_error;
    Config again = LoadOrCreateConfig(path, read_error);
    CHECK(read_error.empty());
    CHECK(again.whitelist.empty());

    std::string save_error;
    CHECK(SaveSettings(path, true, false, ThemeChoice::System, save_error));
    CHECK(save_error.empty());
    Config saved = LoadConfig(path, save_error);
    CHECK(save_error.empty());
    CHECK(saved.replace_typographic);
    CHECK(!saved.strip_markdown);
    CHECK(saved.whitelist.empty());
    CHECK(saved.warnings.empty());

    // A second save must not duplicate the keys, and comments stay.
    CHECK(SaveSettings(path, true, true, ThemeChoice::Dark, save_error));
    saved = LoadConfig(path, save_error);
    CHECK(saved.replace_typographic);
    CHECK(saved.strip_markdown);
    CHECK(saved.theme == ThemeChoice::Dark);
    std::string bytes;
    {
        std::ifstream in(path, std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
    CHECK(bytes.find("ReplaceTypographic=1") != std::string::npos);
    CHECK(bytes.find("StripMarkdown=1") != std::string::npos);
    CHECK(bytes.find("Theme=Dark") != std::string::npos);
    const auto first = bytes.find("ReplaceTypographic=");
    const auto second = bytes.find("ReplaceTypographic=", first + 1);
    CHECK(second == std::string::npos);
    CHECK(bytes.find("; 0151") != std::string::npos);
    CHECK(bytes.find("\xE2\x80\x94") != std::string::npos);

    const fs::path custom_path = dir / "custom.ini";
    {
        std::ofstream out(custom_path, std::ios::binary);
        out << custom;
    }
    CHECK(SaveSettings(custom_path, false, false, ThemeChoice::Light, save_error));
    Config round = LoadConfig(custom_path, save_error);
    CHECK(!round.replace_typographic);
    CHECK(!round.strip_markdown);
    CHECK(round.theme == ThemeChoice::Light);
    CHECK(round.whitelist.size() == 2);
    std::ifstream in(custom_path, std::ios::binary);
    std::string custom_bytes((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
    CHECK(custom_bytes.find("; keep me") != std::string::npos);
    CHECK(custom_bytes.find("; keep this comment") != std::string::npos);

    fs::remove_all(dir, ec);
    CHECK(kMaxCheckedCharacters == 2000000);
}

}  // namespace

int main() {
    TestUnicode();
    TestClasses();
    TestPlainAndRichLookingText();
    TestCharacters();
    TestWhitelist();
    TestMarkdown();
    TestDisplay();
    TestWhitelistTokens();
    TestConfig();
    if (g_failed) {
        std::cerr << g_failed << " failed\n";
        return 1;
    }
    std::cout << "ok\n";
    return 0;
}

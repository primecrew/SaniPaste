// SaniPaste tray application.
// The clipboard is read only when the user asks. There is no clipboard listener.

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#ifndef WINVER
#define WINVER 0x0601
#endif
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x06010000
#endif

#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commctrl.h>
#include <richedit.h>

#include "analyze.h"
#include "config.h"
#include "resource.h"
#include "unicode.h"
#include "version.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <memory>
#include <new>
#include <string>
#include <vector>

#ifdef _MSC_VER
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "gdi32.lib")
#endif

namespace {

constexpr UINT WM_TRAY = WM_APP + 1;
constexpr UINT kPreviewLimit = 32000000;
constexpr size_t kMaxListItems = 1000;
constexpr size_t kMaxHighlights = 8000;

enum CommandId : UINT {
    CMD_CHECK = 4001,
    CMD_SETTINGS = 4002,
    CMD_INI = 4003,
    CMD_HELP = 4004,
    CMD_ABOUT = 4005,
    CMD_EXIT = 4006
};

enum ControlId : int {
    IDC_LIST = 2101,
    IDC_EDIT = 2102,
    IDC_TYPO = 2103,
    IDC_MARKDOWN = 2104,
    IDC_CLEAN = 2105,
    IDC_RESTORE = 2106,
    IDC_STATUS = 2107,
    IDC_REPLACE = 2108,
    IDC_SET_TYPO = 3101,
    IDC_SET_MARKDOWN = 3102,
    IDC_SET_SAVE = 3103,
    IDC_SET_INI = 3104,
    IDC_SET_STATUS = 3105,
    IDC_SET_THEME = 3106,
    IDC_SET_APPLY = 3107,
    IDC_SET_LIST = 3108,
    IDC_SET_FROM = 3109,
    IDC_SET_TO = 3110,
    IDC_SET_ADD = 3111,
    IDC_SET_REMOVE = 3112,
    IDC_SET_DEFAULTS = 3113
};

HINSTANCE g_inst = nullptr;
HWND g_tray = nullptr;
HWND g_report = nullptr;
HWND g_settings = nullptr;
UINT g_taskbar_created = 0;
HICON g_icon_small = nullptr;
HICON g_icon_big = nullptr;
bool g_own_icon_small = false;
bool g_own_icon_big = false;
HMODULE g_msftedit = nullptr;
bool g_tray_v4 = false;
bool g_busy = false;
std::filesystem::path g_ini;
ThemeChoice g_theme = ThemeChoice::System;
bool g_dark = false;
HBRUSH g_window_brush = nullptr;
HBRUSH g_field_brush = nullptr;

static_assert(sizeof(wchar_t) == sizeof(char16_t), "SaniPaste expects a UTF-16 wchar_t");

struct ReportState {
    std::u32string text;
    std::u16string original16;
    std::vector<char32_t> whitelist;
    std::vector<ReplacementRule> replacements;
    std::vector<Finding> findings;
    std::vector<std::string> warnings;
    DisplayText display;
    bool replaced = false;
    bool default_typo = false;
    bool default_markdown = false;
    bool default_replacements = true;
    int dpi = 96;
    HFONT font = nullptr;
    HFONT title_font = nullptr;
    HWND title = nullptr;
    HWND legend1 = nullptr;
    HWND legend2 = nullptr;
    HWND legend3 = nullptr;
    HWND list = nullptr;
    HWND edit = nullptr;
    HWND always = nullptr;
    HWND chk_typo = nullptr;
    HWND chk_md = nullptr;
    HWND chk_replace = nullptr;
    HWND clean = nullptr;
    HWND restore = nullptr;
    HWND close_btn = nullptr;
    HWND status = nullptr;
};

struct SettingsState {
    int dpi = 96;
    HFONT font = nullptr;
    HWND intro1 = nullptr;
    HWND intro2 = nullptr;
    HWND chk_typo = nullptr;
    HWND chk_md = nullptr;
    HWND chk_apply = nullptr;
    HWND rules_label = nullptr;
    HWND list = nullptr;
    HWND from_label = nullptr;
    HWND from = nullptr;
    HWND to_label = nullptr;
    HWND to = nullptr;
    HWND add = nullptr;
    HWND remove = nullptr;
    HWND defaults = nullptr;
    std::vector<ReplacementRule> rules;
    bool seeded = false;
    HWND path_label = nullptr;
    HWND path = nullptr;
    HWND save = nullptr;
    HWND edit_ini = nullptr;
    HWND close_btn = nullptr;
    HWND status = nullptr;
    HWND theme_label = nullptr;
    HWND theme = nullptr;
};

struct BusyFlag {
    bool& flag;
    explicit BusyFlag(bool& flag) : flag(flag) { flag = true; }
    ~BusyFlag() { flag = false; }
};

std::wstring ToWide(std::string_view utf8) {
    const std::u16string utf16 = Utf32ToUtf16(Utf8ToUtf32(utf8));
    return std::wstring(utf16.begin(), utf16.end());
}

std::wstring ToWide(const std::u16string& utf16) {
    return std::wstring(utf16.begin(), utf16.end());
}

void Info(HWND owner, const std::wstring& text) {
    MessageBoxW(owner ? owner : g_tray, text.c_str(), L"SaniPaste",
                MB_OK | MB_ICONINFORMATION | MB_SETFOREGROUND);
}

void Warn(HWND owner, const std::wstring& text) {
    MessageBoxW(owner ? owner : g_tray, text.c_str(), L"SaniPaste",
                MB_OK | MB_ICONWARNING | MB_SETFOREGROUND);
}

template <typename Fn>
Fn LoadUser32(const char* name) {
    FARPROC proc = GetProcAddress(GetModuleHandleW(L"user32.dll"), name);
    Fn fn = nullptr;
    static_assert(sizeof(fn) == sizeof(proc), "function pointer size");
    if (proc) {
        std::memcpy(&fn, &proc, sizeof(fn));
    }
    return fn;
}

int DpiOf(HWND hwnd) {
    using GetDpi = UINT(WINAPI*)(HWND);
    static GetDpi get_dpi = LoadUser32<GetDpi>("GetDpiForWindow");
    if (get_dpi && hwnd) {
        const UINT dpi = get_dpi(hwnd);
        if (dpi >= 96) {
            return static_cast<int>(dpi);
        }
    }
    HDC hdc = GetDC(hwnd);
    const int dpi = hdc ? GetDeviceCaps(hdc, LOGPIXELSX) : 96;
    if (hdc) {
        ReleaseDC(hwnd, hdc);
    }
    return dpi > 0 ? dpi : 96;
}

HFONT MakeFont(int dpi, int point, int weight, const wchar_t* face) {
    LOGFONTW lf{};
    lf.lfHeight = -MulDiv(point, dpi, 72);
    lf.lfWeight = weight;
    lf.lfQuality = CLEARTYPE_QUALITY;
    wcsncpy(lf.lfFaceName, face, LF_FACESIZE - 1);
    lf.lfFaceName[LF_FACESIZE - 1] = L'\0';
    return CreateFontIndirectW(&lf);
}

void ApplyFont(HWND hwnd, HFONT font) {
    if (hwnd && font) {
        SendMessageW(hwnd, WM_SETFONT, reinterpret_cast<WPARAM>(font), TRUE);
    }
}

HWND Child(HWND parent, const wchar_t* cls, const wchar_t* text, DWORD style, DWORD ex, int id) {
    return CreateWindowExW(ex, cls, text, WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, parent,
                           reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), g_inst, nullptr);
}

bool Checked(HWND box) {
    return box && SendMessageW(box, BM_GETCHECK, 0, 0) == BST_CHECKED;
}

void SetChecked(HWND box, bool on) {
    if (box) {
        SendMessageW(box, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
    }
}

std::filesystem::path IniPath() {
    std::wstring buf(32768, L'\0');
    const DWORD n = GetModuleFileNameW(nullptr, buf.data(), static_cast<DWORD>(buf.size()));
    if (n == 0 || n >= buf.size()) {
        return std::filesystem::path(L"sanipaste.ini");
    }
    buf.resize(n);
    const auto slash = buf.find_last_of(L"\\/");
    if (slash == std::wstring::npos) {
        return std::filesystem::path(L"sanipaste.ini");
    }
    buf.resize(slash + 1);
    buf += L"sanipaste.ini";
    return std::filesystem::path(buf);
}

std::filesystem::path GuidePath() {
    const auto dir = IniPath().parent_path();
    if (dir.empty()) {
        return std::filesystem::path(L"docs") / L"index.html";
    }
    return dir / L"docs" / L"index.html";
}

void OpenHelp(HWND owner) {
    const std::filesystem::path path = GuidePath();
    std::error_code exists_error;
    if (!std::filesystem::exists(path, exists_error)) {
        Warn(owner, L"The user guide was not found next to SaniPaste.exe.\n\nIt should be docs\\index.html in the same folder as the program.");
        return;
    }
    const std::wstring wide = path.wstring();
    const INT_PTR result = reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", wide.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        Warn(owner, L"Could not open the user guide. It is docs\\index.html next to SaniPaste.exe.");
    }
}

bool OpenClip(HWND owner) {
    for (int attempt = 0; attempt < 8; ++attempt) {
        if (OpenClipboard(owner)) {
            return true;
        }
        Sleep(15);
    }
    return false;
}

bool ReadClipboard(HWND owner, std::u16string& out, std::wstring& error) {
    out.clear();
    if (!OpenClip(owner)) {
        error = L"Could not open the clipboard. Another program may be using it.";
        return false;
    }
    HANDLE data = GetClipboardData(CF_UNICODETEXT);
    if (!data) {
        CloseClipboard();
        return true;
    }
    const auto* text = static_cast<const wchar_t*>(GlobalLock(data));
    if (!text) {
        CloseClipboard();
        return true;
    }
    const SIZE_T bytes = GlobalSize(data);
    const size_t max_chars = bytes / sizeof(wchar_t);
    size_t length = 0;
    while (length < max_chars && text[length] != L'\0') {
        ++length;
    }
    if (length > kMaxCheckedCharacters) {
        GlobalUnlock(data);
        CloseClipboard();
        error = L"That clipboard text is longer than 2,000,000 characters, so SaniPaste did not check it.";
        return false;
    }
    out.resize(length);
    for (size_t i = 0; i < length; ++i) {
        out[i] = static_cast<char16_t>(text[i]);
    }
    GlobalUnlock(data);
    CloseClipboard();
    return true;
}

bool WriteClipboard(HWND owner, const std::u16string& text, std::wstring& error) {
    if (!OpenClip(owner)) {
        error = L"Could not open the clipboard. Another program may be using it.";
        return false;
    }
    if (!EmptyClipboard()) {
        CloseClipboard();
        error = L"Could not replace the clipboard.";
        return false;
    }
    const size_t bytes = (text.size() + 1) * sizeof(wchar_t);
    HGLOBAL mem = GlobalAlloc(GMEM_MOVEABLE, bytes);
    if (!mem) {
        CloseClipboard();
        error = L"Not enough memory to update the clipboard.";
        return false;
    }
    auto* dest = static_cast<wchar_t*>(GlobalLock(mem));
    if (!dest) {
        GlobalFree(mem);
        CloseClipboard();
        error = L"Not enough memory to update the clipboard.";
        return false;
    }
    for (size_t i = 0; i < text.size(); ++i) {
        dest[i] = static_cast<wchar_t>(text[i]);
    }
    dest[text.size()] = L'\0';
    GlobalUnlock(mem);
    if (!SetClipboardData(CF_UNICODETEXT, mem)) {
        GlobalFree(mem);
        CloseClipboard();
        error = L"Could not put text on the clipboard.";
        return false;
    }
    CloseClipboard();
    return true;
}

void OpenIniFile(HWND owner) {
    std::string error;
    LoadOrCreateConfig(g_ini, error);
    std::error_code exists_error;
    if (!std::filesystem::exists(g_ini, exists_error)) {
        Warn(owner, error.empty() ? L"Could not create sanipaste.ini next to the program." : ToWide(error));
        return;
    }
    const std::wstring path = g_ini.wstring();
    INT_PTR result = reinterpret_cast<INT_PTR>(ShellExecuteW(owner, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL));
    if (result <= 32) {
        const std::wstring args = L"\"" + path + L"\"";
        result = reinterpret_cast<INT_PTR>(
            ShellExecuteW(owner, L"open", L"notepad.exe", args.c_str(), nullptr, SW_SHOWNORMAL));
    }
    if (result <= 32) {
        Warn(owner, L"Could not open sanipaste.ini. It is next to SaniPaste.exe.");
    }
}

void ShowAbout() {
    std::wstring text = L"SaniPaste " SANIPASTE_VERSION_WSTR
                        L"\nPrimeCrew Software\n\n"
                        L"Checks clipboard text when you choose Check clipboard, or when you "
                        L"left-click the tray icon. It does not watch the clipboard.\n\n"
                        L"A check looks for invisible characters, unusual spaces, typographic "
                        L"punctuation (including em dashes), and leftover markdown. HTML and "
                        L"RTF formatting is ignored.\n\n"
                        L"Cleaning always removes invisible characters and turns unusual spaces "
                        L"into normal spaces. Replacing punctuation and stripping markdown are "
                        L"choices, in the check window and in sanipaste.ini.\n\n"
                        L"Help opens the user guide, docs\\index.html next to the program.\n\n"
                        L"SaniPaste does not write to the registry.\n\n"
                        L"Copyright (C) 2026 PrimeCrew Software.\n"
                        L"This program comes with ABSOLUTELY NO WARRANTY.\n"
                        L"Licensed under the GNU GPL v3 or later. See LICENSE.\n\n"
                        L"Settings file:\n";
    text += g_ini.wstring();
    Info(g_tray, text);
}

COLORREF WindowColor() {
    return g_dark ? RGB(32, 32, 32) : RGB(255, 255, 255);
}

COLORREF FieldColor() {
    return g_dark ? RGB(24, 24, 24) : RGB(255, 255, 255);
}

COLORREF TextColor() {
    return g_dark ? RGB(240, 240, 240) : RGB(20, 20, 20);
}

void EnsureThemeBrushes() {
    if (g_window_brush) {
        DeleteObject(g_window_brush);
    }
    if (g_field_brush) {
        DeleteObject(g_field_brush);
    }
    g_window_brush = CreateSolidBrush(WindowColor());
    g_field_brush = CreateSolidBrush(FieldColor());
}

bool WindowsAppsUseDark() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize", 0,
                      KEY_QUERY_VALUE, &key) != ERROR_SUCCESS) {
        return false;
    }
    DWORD value = 1;
    DWORD size = sizeof(value);
    DWORD type = 0;
    const LSTATUS status =
        RegQueryValueExW(key, L"AppsUseLightTheme", nullptr, &type, reinterpret_cast<BYTE*>(&value), &size);
    RegCloseKey(key);
    return status == ERROR_SUCCESS && type == REG_DWORD && value == 0;
}

bool ThemeIsDark(ThemeChoice theme) {
    if (theme == ThemeChoice::Dark) {
        return true;
    }
    if (theme == ThemeChoice::Light) {
        return false;
    }
    return WindowsAppsUseDark();
}

DWORD WindowsBuild() {
    using RtlGetVersionFn = LONG(WINAPI*)(OSVERSIONINFOW*);
    HMODULE ntdll = GetModuleHandleW(L"ntdll.dll");
    if (!ntdll) {
        return 0;
    }
    FARPROC proc = GetProcAddress(ntdll, "RtlGetVersion");
    RtlGetVersionFn get_version = nullptr;
    if (proc) {
        std::memcpy(&get_version, &proc, sizeof(get_version));
    }
    if (!get_version) {
        return 0;
    }
    OSVERSIONINFOW info{};
    info.dwOSVersionInfoSize = sizeof(info);
    if (get_version(&info) != 0) {
        return 0;
    }
    return info.dwBuildNumber;
}

template <typename Fn>
Fn LoadProc(HMODULE module, const char* name) {
    Fn fn = nullptr;
    if (!module) {
        return fn;
    }
    FARPROC proc = GetProcAddress(module, name);
    if (proc) {
        std::memcpy(&fn, &proc, sizeof(fn));
    }
    return fn;
}

void ApplyMenuTheme() {
    // uxtheme ordinals are undocumented. They are widely used for dark menus
    // and this call is skipped when the entry is missing.
    HMODULE uxtheme = LoadLibraryW(L"uxtheme.dll");
    if (!uxtheme) {
        return;
    }
    const DWORD build = WindowsBuild();
    if (build >= 18362) {
        using SetPreferredAppMode = int(WINAPI*)(int);
        using FlushMenuThemes = void(WINAPI*)();
        auto set_mode = LoadProc<SetPreferredAppMode>(uxtheme, MAKEINTRESOURCEA(135));
        auto flush = LoadProc<FlushMenuThemes>(uxtheme, MAKEINTRESOURCEA(136));
        if (set_mode) {
            int mode = 1;  // AllowDark: follow the system
            if (g_theme == ThemeChoice::Dark) {
                mode = 2;
            } else if (g_theme == ThemeChoice::Light) {
                mode = 3;
            }
            set_mode(mode);
        }
        if (flush) {
            flush();
        }
    } else if (build >= 17763) {
        using AllowDarkModeForApp = BOOL(WINAPI*)(BOOL);
        auto allow = LoadProc<AllowDarkModeForApp>(uxtheme, MAKEINTRESOURCEA(135));
        if (allow) {
            allow(g_dark ? TRUE : FALSE);
        }
    }
    FreeLibrary(uxtheme);
}

void ApplyTitleBar(HWND hwnd) {
    if (!hwnd) {
        return;
    }
    HMODULE dwm = LoadLibraryW(L"dwmapi.dll");
    if (dwm) {
        using DwmSet = HRESULT(WINAPI*)(HWND, DWORD, LPCVOID, DWORD);
        auto set_attr = LoadProc<DwmSet>(dwm, "DwmSetWindowAttribute");
        if (set_attr) {
            const BOOL dark = g_dark ? TRUE : FALSE;
            if (FAILED(set_attr(hwnd, 20, &dark, sizeof(dark)))) {
                set_attr(hwnd, 19, &dark, sizeof(dark));
            }
        }
        FreeLibrary(dwm);
    }
    HMODULE uxtheme = LoadLibraryW(L"uxtheme.dll");
    if (uxtheme) {
        using AllowDark = BOOL(WINAPI*)(HWND, BOOL);
        auto allow = LoadProc<AllowDark>(uxtheme, MAKEINTRESOURCEA(133));
        if (allow) {
            allow(hwnd, g_dark ? TRUE : FALSE);
        }
        FreeLibrary(uxtheme);
    }
}

BOOL CALLBACK ThemeChildProc(HWND child, LPARAM) {
    HMODULE uxtheme = LoadLibraryW(L"uxtheme.dll");
    if (uxtheme) {
        using SetTheme = HRESULT(WINAPI*)(HWND, LPCWSTR, LPCWSTR);
        auto set_theme = LoadProc<SetTheme>(uxtheme, "SetWindowTheme");
        if (set_theme) {
            set_theme(child, g_dark ? L"DarkMode_Explorer" : L"Explorer", nullptr);
        }
        using AllowDark = BOOL(WINAPI*)(HWND, BOOL);
        auto allow = LoadProc<AllowDark>(uxtheme, MAKEINTRESOURCEA(133));
        if (allow) {
            allow(child, g_dark ? TRUE : FALSE);
        }
        FreeLibrary(uxtheme);
    }
    InvalidateRect(child, nullptr, TRUE);
    return TRUE;
}

void ApplyWindowTheme(HWND hwnd) {
    if (!hwnd || !IsWindow(hwnd)) {
        return;
    }
    ApplyTitleBar(hwnd);
    EnumChildWindows(hwnd, ThemeChildProc, 0);
    InvalidateRect(hwnd, nullptr, TRUE);
}

LRESULT ThemeCtlColor(HDC hdc, bool field) {
    SetTextColor(hdc, TextColor());
    SetBkColor(hdc, field ? FieldColor() : WindowColor());
    SetBkMode(hdc, OPAQUE);
    return reinterpret_cast<LRESULT>(field ? g_field_brush : g_window_brush);
}

void PaintRuleList(SettingsState* state);

void ApplyAppearance() {
    g_dark = ThemeIsDark(g_theme);
    EnsureThemeBrushes();
    ApplyMenuTheme();
    ApplyWindowTheme(g_tray);
    ApplyWindowTheme(g_report);
    ApplyWindowTheme(g_settings);
    if (g_settings && IsWindow(g_settings)) {
        auto* settings = reinterpret_cast<SettingsState*>(GetWindowLongPtrW(g_settings, GWLP_USERDATA));
        PaintRuleList(settings);
    }
}

COLORREF KindColor(IssueKind kind) {
    switch (kind) {
        case IssueKind::Invisible:
            return RGB(255, 186, 186);
        case IssueKind::UnusualSpace:
            return RGB(255, 214, 102);
        case IssueKind::Typographic:
            return RGB(186, 214, 255);
        case IssueKind::Markdown:
            return RGB(255, 204, 153);
        case IssueKind::Replacement:
            return RGB(158, 227, 212);
    }
    return RGB(255, 255, 255);
}

void PaintHighlights(HWND edit, const DisplayText& display) {
    if (!edit) {
        return;
    }
    SendMessageW(edit, WM_SETREDRAW, FALSE, 0);
    size_t painted = 0;
    auto paint_kind = [&](IssueKind kind) {
        for (const DisplayRange& range : display.ranges) {
            if (range.kind != kind || painted >= kMaxHighlights) {
                continue;
            }
            if (range.end <= range.start || range.end > static_cast<size_t>(LONG_MAX)) {
                continue;
            }
            CHARRANGE span;
            span.cpMin = static_cast<LONG>(range.start);
            span.cpMax = static_cast<LONG>(range.end);
            SendMessageW(edit, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&span));
            CHARFORMAT2W format{};
            format.cbSize = sizeof(format);
            format.dwMask = CFM_BACKCOLOR | CFM_COLOR;
            format.dwEffects = 0;
            format.crTextColor = RGB(20, 20, 20);
            format.crBackColor = KindColor(kind);
            SendMessageW(edit, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format));
            ++painted;
        }
    };
    // Markdown first, then character colors, so a marked character stays visible.
    paint_kind(IssueKind::Markdown);
    paint_kind(IssueKind::Replacement);
    paint_kind(IssueKind::Typographic);
    paint_kind(IssueKind::UnusualSpace);
    paint_kind(IssueKind::Invisible);
    CHARRANGE home;
    home.cpMin = 0;
    home.cpMax = 0;
    SendMessageW(edit, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&home));
    SendMessageW(edit, EM_SCROLLCARET, 0, 0);
    SendMessageW(edit, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(edit, nullptr, TRUE);
}

void FillPreview(ReportState* state) {
    if (!state->edit) {
        return;
    }
    const std::wstring wide = ToWide(state->display.text);
    SendMessageW(state->edit, EM_EXLIMITTEXT, 0, kPreviewLimit);
    SendMessageW(state->edit, EM_SETBKGNDCOLOR, 0, FieldColor());
    SendMessageW(state->edit, WM_SETTEXT, 0, reinterpret_cast<LPARAM>(wide.c_str()));
    CHARFORMAT2W font{};
    font.cbSize = sizeof(font);
    font.dwMask = CFM_FACE | CFM_SIZE | CFM_COLOR;
    font.dwEffects = 0;
    font.crTextColor = TextColor();
    font.yHeight = 11 * 20;
    wcsncpy(font.szFaceName, L"Consolas", LF_FACESIZE - 1);
    font.szFaceName[LF_FACESIZE - 1] = L'\0';
    SendMessageW(state->edit, EM_SETCHARFORMAT, SCF_ALL, reinterpret_cast<LPARAM>(&font));
    PaintHighlights(state->edit, state->display);
    SendMessageW(state->edit, EM_SETREADONLY, TRUE, 0);
}

void SelectFinding(ReportState* state, size_t index) {
    if (!state->edit) {
        return;
    }
    for (const DisplayRange& range : state->display.ranges) {
        if (range.finding_index != index || range.end <= range.start ||
            range.end > static_cast<size_t>(LONG_MAX)) {
            continue;
        }
        CHARRANGE span;
        span.cpMin = static_cast<LONG>(range.start);
        span.cpMax = static_cast<LONG>(range.end);
        SendMessageW(state->edit, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&span));
        SendMessageW(state->edit, EM_SCROLLCARET, 0, 0);
        return;
    }
}

void OnClean(HWND hwnd, ReportState* state) {
    CleanOptions options;
    options.replace_typographic = Checked(state->chk_typo);
    options.strip_markdown = Checked(state->chk_md);
    options.apply_replacements = Checked(state->chk_replace);
    const std::u32string cleaned = CleanText(state->text, options, state->whitelist, state->replacements);
    if (cleaned == state->text) {
        SetWindowTextW(state->status,
                       L"Nothing was changed. With these choices the cleaned text matches the clipboard, "
                       L"so the clipboard was left as it is.");
        return;
    }
    std::wstring error;
    if (!WriteClipboard(hwnd, Utf32ToUtf16(cleaned), error)) {
        SetWindowTextW(state->status, error.c_str());
        return;
    }
    state->replaced = true;
    EnableWindow(state->restore, TRUE);
    SetWindowTextW(state->status,
                   L"Cleaned plain text is on the clipboard. This window still shows the original. "
                   L"Restore original puts that plain text back.");
}

void OnRestore(HWND hwnd, ReportState* state) {
    if (!state->replaced) {
        return;
    }
    std::wstring error;
    if (!WriteClipboard(hwnd, state->original16, error)) {
        SetWindowTextW(state->status, error.c_str());
        return;
    }
    state->replaced = false;
    EnableWindow(state->restore, FALSE);
    SetWindowTextW(state->status, L"Original plain text is back on the clipboard.");
}

void LayoutReport(HWND hwnd) {
    auto* state = reinterpret_cast<ReportState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!state) {
        return;
    }
    RECT client{};
    GetClientRect(hwnd, &client);
    const int dpi = state->dpi > 0 ? state->dpi : 96;
    const int pad = MulDiv(12, dpi, 96);
    const int gap = MulDiv(8, dpi, 96);
    const int width = std::max(0, static_cast<int>(client.right) - pad * 2);
    int y = pad;
    auto place = [&](HWND child, int height) {
        if (child) {
            MoveWindow(child, pad, y, width, height, TRUE);
        }
        y += height;
    };
    place(state->title, MulDiv(24, dpi, 96));
    y += MulDiv(2, dpi, 96);
    place(state->legend1, MulDiv(18, dpi, 96));
    place(state->legend2, MulDiv(18, dpi, 96));
    place(state->legend3, MulDiv(18, dpi, 96));
    y += gap;

    const int list_top = y;
    const int status_h = MulDiv(52, dpi, 96);
    const int button_h = MulDiv(28, dpi, 96);
    const int check_h = MulDiv(22, dpi, 96);
    const int always_h = MulDiv(36, dpi, 96);
    const int bottom = pad + status_h + MulDiv(4, dpi, 96) + button_h + gap + check_h + check_h + check_h +
                       MulDiv(4, dpi, 96) + always_h + gap;
    int list_h = MulDiv(116, dpi, 96);
    int edit_top = list_top + list_h + gap;
    int edit_h = static_cast<int>(client.bottom) - bottom - edit_top;
    if (edit_h < MulDiv(72, dpi, 96)) {
        const int shortfall = MulDiv(72, dpi, 96) - edit_h;
        list_h = std::max(MulDiv(48, dpi, 96), list_h - shortfall);
        edit_top = list_top + list_h + gap;
        edit_h = static_cast<int>(client.bottom) - bottom - edit_top;
        if (edit_h < MulDiv(40, dpi, 96)) {
            edit_h = MulDiv(40, dpi, 96);
        }
    }
    if (state->list) {
        MoveWindow(state->list, pad, list_top, width, list_h, TRUE);
    }
    if (state->edit) {
        MoveWindow(state->edit, pad, edit_top, width, edit_h, TRUE);
    }

    int yb = static_cast<int>(client.bottom) - pad - status_h;
    if (state->status) {
        MoveWindow(state->status, pad, yb, width, status_h, TRUE);
    }
    yb -= MulDiv(4, dpi, 96) + button_h;
    const int clean_w = MulDiv(250, dpi, 96);
    const int restore_w = MulDiv(150, dpi, 96);
    const int close_w = MulDiv(90, dpi, 96);
    const int bgap = MulDiv(8, dpi, 96);
    if (state->clean) {
        MoveWindow(state->clean, pad, yb, clean_w, button_h, TRUE);
    }
    if (state->restore) {
        MoveWindow(state->restore, pad + clean_w + bgap, yb, restore_w, button_h, TRUE);
    }
    if (state->close_btn) {
        MoveWindow(state->close_btn, pad + clean_w + bgap + restore_w + bgap, yb, close_w, button_h, TRUE);
    }
    yb -= gap + check_h;
    if (state->chk_replace) {
        MoveWindow(state->chk_replace, pad, yb, width, check_h, TRUE);
    }
    yb -= check_h;
    if (state->chk_md) {
        MoveWindow(state->chk_md, pad, yb, width, check_h, TRUE);
    }
    yb -= check_h;
    if (state->chk_typo) {
        MoveWindow(state->chk_typo, pad, yb, width, check_h, TRUE);
    }
    yb -= MulDiv(4, dpi, 96) + always_h;
    if (state->always) {
        MoveWindow(state->always, pad, yb, width, always_h, TRUE);
    }
}

void RebuildReportFonts(ReportState* state) {
    if (state->font) {
        DeleteObject(state->font);
    }
    if (state->title_font) {
        DeleteObject(state->title_font);
    }
    state->font = MakeFont(state->dpi, 9, FW_NORMAL, L"Segoe UI");
    state->title_font = MakeFont(state->dpi, 12, FW_SEMIBOLD, L"Segoe UI");
    ApplyFont(state->title, state->title_font);
    ApplyFont(state->legend1, state->font);
    ApplyFont(state->legend2, state->font);
    ApplyFont(state->legend3, state->font);
    ApplyFont(state->list, state->font);
    ApplyFont(state->always, state->font);
    ApplyFont(state->chk_typo, state->font);
    ApplyFont(state->chk_md, state->font);
    ApplyFont(state->chk_replace, state->font);
    ApplyFont(state->clean, state->font);
    ApplyFont(state->restore, state->font);
    ApplyFont(state->close_btn, state->font);
    ApplyFont(state->status, state->font);
}

void CenterClient(HWND hwnd, int client_w, int client_h) {
    RECT outer{0, 0, client_w, client_h};
    const DWORD style = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_STYLE));
    const DWORD ex = static_cast<DWORD>(GetWindowLongPtrW(hwnd, GWL_EXSTYLE));
    AdjustWindowRectEx(&outer, style, FALSE, ex);
    int width = outer.right - outer.left;
    int height = outer.bottom - outer.top;
    POINT cursor{};
    GetCursorPos(&cursor);
    HMONITOR monitor = MonitorFromPoint(cursor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info{};
    info.cbSize = sizeof(info);
    GetMonitorInfoW(monitor, &info);
    const int work_w = info.rcWork.right - info.rcWork.left;
    const int work_h = info.rcWork.bottom - info.rcWork.top;
    if (width > work_w) {
        width = work_w;
    }
    if (height > work_h) {
        height = work_h;
    }
    const int x = info.rcWork.left + (work_w - width) / 2;
    const int y = info.rcWork.top + (work_h - height) / 2;
    SetWindowPos(hwnd, nullptr, x, y, width, height, SWP_NOZORDER | SWP_NOACTIVATE);
}

void FitListWidth(HWND list, HFONT font) {
    if (!list) {
        return;
    }
    HDC dc = GetDC(list);
    if (!dc) {
        return;
    }
    HGDIOBJ previous = nullptr;
    if (font) {
        previous = SelectObject(dc, font);
    }
    int widest = 0;
    const LRESULT count = SendMessageW(list, LB_GETCOUNT, 0, 0);
    for (LRESULT i = 0; i < count; ++i) {
        const LRESULT chars = SendMessageW(list, LB_GETTEXTLEN, static_cast<WPARAM>(i), 0);
        if (chars <= 0 || chars > 4000) {
            continue;
        }
        std::wstring line(static_cast<size_t>(chars) + 1, L'\0');
        SendMessageW(list, LB_GETTEXT, static_cast<WPARAM>(i), reinterpret_cast<LPARAM>(line.data()));
        SIZE size{};
        if (GetTextExtentPoint32W(dc, line.c_str(), static_cast<int>(chars), &size) && size.cx > widest) {
            widest = size.cx;
        }
    }
    if (previous) {
        SelectObject(dc, previous);
    }
    ReleaseDC(list, dc);
    SendMessageW(list, LB_SETHORIZONTALEXTENT, static_cast<WPARAM>(widest + 8), 0);
}

void PopulateReport(HWND hwnd, ReportState* state) {
    std::wstring heading = L"SaniPaste found " + std::to_wstring(state->findings.size());
    heading += state->findings.size() == 1 ? L" problem" : L" problems";
    SetWindowTextW(hwnd, heading.c_str());
    SetWindowTextW(state->title, heading.c_str());

    for (const std::string& warning : state->warnings) {
        const std::wstring line = L"sanipaste.ini: " + ToWide(warning);
        const LRESULT row = SendMessageW(state->list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
        if (row >= 0) {
            SendMessageW(state->list, LB_SETITEMDATA, static_cast<WPARAM>(row), static_cast<LPARAM>(-1));
        }
    }
    const size_t shown = std::min(state->findings.size(), kMaxListItems);
    for (size_t i = 0; i < shown; ++i) {
        const std::wstring line = ToWide(DescribeFinding(state->findings[i]));
        const LRESULT row = SendMessageW(state->list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(line.c_str()));
        if (row >= 0) {
            SendMessageW(state->list, LB_SETITEMDATA, static_cast<WPARAM>(row), static_cast<LPARAM>(i));
        }
    }
    if (state->findings.size() > shown) {
        const std::wstring more = L"... and " + std::to_wstring(state->findings.size() - shown) + L" more";
        const LRESULT row = SendMessageW(state->list, LB_ADDSTRING, 0, reinterpret_cast<LPARAM>(more.c_str()));
        if (row >= 0) {
            SendMessageW(state->list, LB_SETITEMDATA, static_cast<WPARAM>(row), static_cast<LPARAM>(-1));
        }
    }
    FitListWidth(state->list, state->font);

    SetChecked(state->chk_typo, state->default_typo);
    SetChecked(state->chk_md, state->default_markdown);
    SetChecked(state->chk_replace, state->default_replacements);
    EnableWindow(state->restore, FALSE);
    std::wstring status = L"Click a row to show it. Nothing changes until you copy a cleaned version.";
    if (!state->warnings.empty()) {
        status += L" Notes from sanipaste.ini are at the top of the list.";
    }
    if (state->findings.size() > shown) {
        status += L" The list shows the first 1000.";
    }
    if (!state->edit) {
        status += L" The highlighted view could not be created.";
    }
    SetWindowTextW(state->status, status.c_str());
    FillPreview(state);
}

LRESULT CALLBACK ReportProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* state = reinterpret_cast<ReportState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
            state = reinterpret_cast<ReportState*>(created->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
            state->dpi = DpiOf(hwnd);
            const DWORD static_style = SS_LEFT | SS_NOPREFIX;
            const DWORD wrap_style = SS_LEFT | SS_NOPREFIX | SS_EDITCONTROL;
            state->title = Child(hwnd, L"STATIC", L"", static_style, 0, 0);
            state->legend1 = Child(hwnd, L"STATIC",
                                   L"Pink: invisible, shown as [ZWSP] and similar.    Amber: unusual space, shown as a middle dot.",
                                   static_style, 0, 0);
            state->legend2 = Child(hwnd, L"STATIC",
                                   L"Blue: typographic punctuation.    Orange: leftover markdown.", static_style, 0, 0);
            state->legend3 = Child(hwnd, L"STATIC", L"Teal: custom replacement, such as an arrow or a math symbol.",
                                   static_style, 0, 0);
            state->list = Child(hwnd, L"LISTBOX", L"",
                                LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | WS_VSCROLL | WS_HSCROLL | WS_TABSTOP | WS_BORDER, 0,
                                IDC_LIST);
            if (g_msftedit) {
                state->edit = Child(hwnd, MSFTEDIT_CLASS, L"",
                                    ES_MULTILINE | ES_AUTOVSCROLL | ES_NOHIDESEL | WS_VSCROLL | WS_TABSTOP,
                                    WS_EX_CLIENTEDGE, IDC_EDIT);
            }
            state->always = Child(hwnd, L"STATIC",
                                  L"Cleaning always removes invisible characters and turns unusual spaces into normal spaces.",
                                  wrap_style, 0, 0);
            state->chk_typo = Child(hwnd, L"BUTTON",
                                    L"Also replace typographic punctuation with plain ASCII (quotes, dashes, ellipsis)",
                                    BS_AUTOCHECKBOX | WS_TABSTOP, 0, IDC_TYPO);
            state->chk_md = Child(hwnd, L"BUTTON", L"Also strip leftover markdown (**bold**, headings, lists)",
                                  BS_AUTOCHECKBOX | WS_TABSTOP, 0, IDC_MARKDOWN);
            state->chk_replace = Child(hwnd, L"BUTTON", L"Also apply custom replacements (e.g. \x2192 -> ->)",
                                       BS_AUTOCHECKBOX | WS_TABSTOP, 0, IDC_REPLACE);
            state->clean = Child(hwnd, L"BUTTON", L"&Copy cleaned text", WS_TABSTOP | BS_DEFPUSHBUTTON, 0, IDC_CLEAN);
            state->restore = Child(hwnd, L"BUTTON", L"&Restore original", WS_TABSTOP, 0, IDC_RESTORE);
            state->close_btn = Child(hwnd, L"BUTTON", L"Close", WS_TABSTOP, 0, IDCANCEL);
            state->status = Child(hwnd, L"STATIC", L"", wrap_style, 0, IDC_STATUS);
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_icon_big));
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_icon_small));
            ApplyWindowTheme(hwnd);
            RebuildReportFonts(state);
            try {
                PopulateReport(hwnd, state);
            } catch (const std::bad_alloc&) {
                SetWindowTextW(state->status, L"Not enough memory to show the clipboard text.");
            }
            CenterClient(hwnd, MulDiv(880, state->dpi, 96), MulDiv(720, state->dpi, 96));
            return 0;
        }
        case WM_SIZE:
            LayoutReport(hwnd);
            return 0;
        case WM_ERASEBKGND: {
            RECT client{};
            GetClientRect(hwnd, &client);
            FillRect(reinterpret_cast<HDC>(wp), &client, g_window_brush ? g_window_brush : GetSysColorBrush(COLOR_WINDOW));
            return 1;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORDLG:
            return ThemeCtlColor(reinterpret_cast<HDC>(wp), false);
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT:
            return ThemeCtlColor(reinterpret_cast<HDC>(wp), true);
        case WM_DPICHANGED: {
            if (!state) {
                break;
            }
            state->dpi = HIWORD(wp);
            auto* suggested = reinterpret_cast<RECT*>(lp);
            SetWindowPos(hwnd, nullptr, suggested->left, suggested->top, suggested->right - suggested->left,
                         suggested->bottom - suggested->top, SWP_NOZORDER | SWP_NOACTIVATE);
            RebuildReportFonts(state);
            LayoutReport(hwnd);
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* limits = reinterpret_cast<MINMAXINFO*>(lp);
            const int dpi = state ? state->dpi : 96;
            limits->ptMinTrackSize.x = MulDiv(720, dpi, 96);
            limits->ptMinTrackSize.y = MulDiv(520, dpi, 96);
            return 0;
        }
        case WM_COMMAND: {
            if (!state) {
                break;
            }
            const int id = LOWORD(wp);
            const int code = HIWORD(wp);
            if (id == IDC_LIST && code == LBN_SELCHANGE) {
                const LRESULT row = SendMessageW(state->list, LB_GETCURSEL, 0, 0);
                if (row >= 0) {
                    const LRESULT data = SendMessageW(state->list, LB_GETITEMDATA, static_cast<WPARAM>(row), 0);
                    if (data != LB_ERR && data >= 0) {
                        SelectFinding(state, static_cast<size_t>(data));
                    }
                }
                return 0;
            }
            if (id == IDC_CLEAN) {
                try {
                    OnClean(hwnd, state);
                } catch (const std::bad_alloc&) {
                    SetWindowTextW(state->status, L"Not enough memory to clean the clipboard.");
                }
                return 0;
            }
            if (id == IDC_RESTORE) {
                OnRestore(hwnd, state);
                return 0;
            }
            if (id == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_NCDESTROY:
            if (state) {
                if (state->font) {
                    DeleteObject(state->font);
                }
                if (state->title_font) {
                    DeleteObject(state->title_font);
                }
                delete state;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            if (g_report == hwnd) {
                g_report = nullptr;
            }
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

std::wstring RuleText(const std::u32string& text) {
    if (text.empty()) {
        return L"(delete)";
    }
    std::wstring shown = ToWide(Utf32ToUtf16(text));
    // A single symbol is also named by code, so the rule stays readable
    // when the window font has no glyph for it.
    if (text.size() == 1 && text[0] > 127) {
        char code[16];
        std::snprintf(code, sizeof(code), "  U+%04X", static_cast<unsigned>(text[0]));
        shown += ToWide(code);
    }
    return shown;
}

void PaintRuleList(SettingsState* state) {
    if (!state || !state->list) {
        return;
    }
    ListView_SetBkColor(state->list, FieldColor());
    ListView_SetTextBkColor(state->list, FieldColor());
    ListView_SetTextColor(state->list, TextColor());
    InvalidateRect(state->list, nullptr, TRUE);
    HWND header = ListView_GetHeader(state->list);
    if (header) {
        InvalidateRect(header, nullptr, TRUE);
    }
}

WNDPROC g_header_proc = nullptr;

LRESULT CALLBACK RuleHeaderProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_PAINT && g_dark) {
        PAINTSTRUCT ps{};
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT client{};
        GetClientRect(hwnd, &client);
        FillRect(hdc, &client, g_field_brush ? g_field_brush : GetSysColorBrush(COLOR_WINDOW));
        SetBkMode(hdc, TRANSPARENT);
        SetTextColor(hdc, TextColor());
        HFONT font = reinterpret_cast<HFONT>(SendMessageW(hwnd, WM_GETFONT, 0, 0));
        HGDIOBJ old_font = font ? SelectObject(hdc, font) : nullptr;
        HPEN pen = CreatePen(PS_SOLID, 1, RGB(90, 90, 90));
        HGDIOBJ old_pen = SelectObject(hdc, pen);
        const int count = Header_GetItemCount(hwnd);
        for (int i = 0; i < count; ++i) {
            RECT rc{};
            if (!Header_GetItemRect(hwnd, i, &rc)) {
                continue;
            }
            wchar_t text[64] = {};
            HDITEMW item{};
            item.mask = HDI_TEXT;
            item.pszText = text;
            item.cchTextMax = 64;
            Header_GetItem(hwnd, i, &item);
            RECT text_rc = rc;
            text_rc.left += 6;
            text_rc.right -= 4;
            DrawTextW(hdc, text, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
            MoveToEx(hdc, rc.right - 1, rc.top, nullptr);
            LineTo(hdc, rc.right - 1, rc.bottom);
        }
        MoveToEx(hdc, client.left, client.bottom - 1, nullptr);
        LineTo(hdc, client.right, client.bottom - 1);
        SelectObject(hdc, old_pen);
        if (old_font) {
            SelectObject(hdc, old_font);
        }
        DeleteObject(pen);
        EndPaint(hwnd, &ps);
        return 0;
    }
    if (msg == WM_ERASEBKGND && g_dark) {
        return 1;
    }
    return CallWindowProcW(g_header_proc, hwnd, msg, wp, lp);
}

void HookRuleHeader(HWND list) {
    HWND header = list ? ListView_GetHeader(list) : nullptr;
    if (!header || GetPropW(header, L"SaniPasteHeader")) {
        return;
    }
    auto previous = reinterpret_cast<WNDPROC>(
        SetWindowLongPtrW(header, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(RuleHeaderProc)));
    if (!g_header_proc) {
        g_header_proc = previous;
    }
    SetPropW(header, L"SaniPasteHeader", reinterpret_cast<HANDLE>(1));
}

// The stock header stays light. In the dark theme, paint Replace and With
// with the same field colors as the rows.
LRESULT PaintRuleHeader(NMCUSTOMDRAW* draw) {
    if (!draw || !g_dark) {
        return CDRF_DODEFAULT;
    }
    if (draw->dwDrawStage == CDDS_PREPAINT) {
        return CDRF_NOTIFYITEMDRAW;
    }
    if (draw->dwDrawStage != CDDS_ITEMPREPAINT) {
        return CDRF_DODEFAULT;
    }
    RECT rc = draw->rc;
    FillRect(draw->hdc, &rc, g_field_brush ? g_field_brush : GetSysColorBrush(COLOR_WINDOW));
    wchar_t text[64] = {};
    HDITEMW item{};
    item.mask = HDI_TEXT;
    item.pszText = text;
    item.cchTextMax = 64;
    Header_GetItem(draw->hdr.hwndFrom, static_cast<int>(draw->dwItemSpec), &item);
    SetBkMode(draw->hdc, TRANSPARENT);
    SetTextColor(draw->hdc, TextColor());
    RECT text_rc = rc;
    text_rc.left += 6;
    text_rc.right -= 4;
    DrawTextW(draw->hdc, text, -1, &text_rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS | DT_NOPREFIX);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(90, 90, 90));
    HGDIOBJ old = SelectObject(draw->hdc, pen);
    MoveToEx(draw->hdc, rc.right - 1, rc.top, nullptr);
    LineTo(draw->hdc, rc.right - 1, rc.bottom);
    MoveToEx(draw->hdc, rc.left, rc.bottom - 1, nullptr);
    LineTo(draw->hdc, rc.right, rc.bottom - 1);
    SelectObject(draw->hdc, old);
    DeleteObject(pen);
    return CDRF_SKIPDEFAULT;
}

void FillRuleList(SettingsState* state) {
    if (!state || !state->list) {
        return;
    }
    ListView_DeleteAllItems(state->list);
    for (size_t i = 0; i < state->rules.size(); ++i) {
        std::wstring replace = RuleText(state->rules[i].replace);
        std::wstring with = RuleText(state->rules[i].with);
        LVITEMW item{};
        item.mask = LVIF_TEXT;
        item.iItem = static_cast<int>(i);
        item.pszText = replace.data();
        ListView_InsertItem(state->list, &item);
        ListView_SetItemText(state->list, static_cast<int>(i), 1, with.data());
    }
    RECT list_client{};
    GetClientRect(state->list, &list_client);
    const int dpi = state->dpi > 0 ? state->dpi : 96;
    const int list_w = std::max(0, static_cast<int>(list_client.right) - MulDiv(4, dpi, 96));
    ListView_SetColumnWidth(state->list, 0, list_w / 2);
    ListView_SetColumnWidth(state->list, 1, list_w - list_w / 2);
    PaintRuleList(state);
}

int SelectedRule(SettingsState* state) {
    if (!state || !state->list) {
        return -1;
    }
    return ListView_GetNextItem(state->list, -1, LVNI_SELECTED);
}

std::u32string EditText(HWND edit) {
    if (!edit) {
        return {};
    }
    const int n = GetWindowTextLengthW(edit);
    if (n <= 0) {
        return {};
    }
    std::wstring wide(static_cast<size_t>(n) + 1, L'\0');
    GetWindowTextW(edit, wide.data(), n + 1);
    wide.resize(static_cast<size_t>(n));
    return Utf16ToUtf32(std::u16string(wide.begin(), wide.end()));
}

bool ReadRuleEdits(SettingsState* state, ReplacementRule& rule, std::wstring& error) {
    const std::u32string from = EditText(state->from);
    const std::u32string to = EditText(state->to);
    if (from.empty()) {
        error = L"Replace cannot be empty.";
        return false;
    }
    if (from.size() > 64 || to.size() > 256) {
        error = L"Replace can be up to 64 characters, and With up to 256.";
        return false;
    }
    // A code such as U+2192 in the Replace box means that character.
    // Anything else is the literal text, including spaces.
    std::string why;
    ReplacementRule parsed;
    const std::u32string line = FormatReplacementLine(ReplacementRule{from, to});
    if (!ParseReplacementLine(line, parsed, why)) {
        error = L"That replacement could not be read.";
        return false;
    }
    rule = std::move(parsed);
    return true;
}

void ShowSelectedRule(SettingsState* state) {
    const int index = SelectedRule(state);
    if (index < 0 || static_cast<size_t>(index) >= state->rules.size()) {
        return;
    }
    const std::u32string& replace = state->rules[static_cast<size_t>(index)].replace;
    const std::u32string& with = state->rules[static_cast<size_t>(index)].with;
    SetWindowTextW(state->from, ToWide(Utf32ToUtf16(replace)).c_str());
    SetWindowTextW(state->to, ToWide(Utf32ToUtf16(with)).c_str());
}

void LoadSettingChecks(SettingsState* state) {
    std::string error;
    const Config cfg = LoadOrCreateConfig(g_ini, error);
    SetChecked(state->chk_typo, cfg.replace_typographic);
    SetChecked(state->chk_md, cfg.strip_markdown);
    SetChecked(state->chk_apply, cfg.apply_replacements);
    state->rules = cfg.replacements;
    state->seeded = !cfg.replacements_from_file;
    FillRuleList(state);
    if (state->theme) {
        int index = 0;
        if (cfg.theme == ThemeChoice::Light) {
            index = 1;
        } else if (cfg.theme == ThemeChoice::Dark) {
            index = 2;
        }
        SendMessageW(state->theme, CB_SETCURSEL, static_cast<WPARAM>(index), 0);
    }
    if (!error.empty() && state->status) {
        SetWindowTextW(state->status, ToWide(error).c_str());
    } else if (state->seeded && state->status) {
        SetWindowTextW(state->status,
                       L"The built-in replacements are shown. Save writes them to sanipaste.ini.");
    } else if (state->status) {
        SetWindowTextW(state->status, L"Select a rule to edit it. Save writes sanipaste.ini.");
    }
}

void LayoutSettings(HWND hwnd) {
    auto* state = reinterpret_cast<SettingsState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    if (!state) {
        return;
    }
    RECT client{};
    GetClientRect(hwnd, &client);
    const int dpi = state->dpi > 0 ? state->dpi : 96;
    const int pad = MulDiv(14, dpi, 96);
    const int width = std::max(0, static_cast<int>(client.right) - pad * 2);
    int y = pad;
    auto place = [&](HWND child, int height) {
        if (child) {
            MoveWindow(child, pad, y, width, height, TRUE);
        }
        y += height + MulDiv(4, dpi, 96);
    };
    place(state->intro1, MulDiv(22, dpi, 96));
    place(state->intro2, MulDiv(22, dpi, 96));
    y += MulDiv(4, dpi, 96);
    place(state->chk_typo, MulDiv(22, dpi, 96));
    place(state->chk_md, MulDiv(22, dpi, 96));
    place(state->chk_apply, MulDiv(22, dpi, 96));
    y += MulDiv(4, dpi, 96);
    place(state->theme_label, MulDiv(18, dpi, 96));
    if (state->theme) {
        MoveWindow(state->theme, pad, y, width, MulDiv(120, dpi, 96), TRUE);
    }
    y += MulDiv(28, dpi, 96);
    place(state->rules_label, MulDiv(18, dpi, 96));

    const int button_h = MulDiv(28, dpi, 96);
    const int status_h = MulDiv(36, dpi, 96);
    const int path_h = MulDiv(18, dpi, 96);
    const int edit_h = MulDiv(24, dpi, 96);
    const int label_w = MulDiv(70, dpi, 96);
    const int reserved = button_h + MulDiv(8, dpi, 96) + edit_h + MulDiv(6, dpi, 96) + edit_h +
                         MulDiv(8, dpi, 96) + button_h + MulDiv(8, dpi, 96) + path_h + MulDiv(4, dpi, 96) +
                         path_h + MulDiv(4, dpi, 96) + button_h + MulDiv(8, dpi, 96) + status_h + pad;
    int list_h = static_cast<int>(client.bottom) - y - reserved;
    if (list_h < MulDiv(90, dpi, 96)) {
        list_h = MulDiv(90, dpi, 96);
    }
    if (state->list) {
        MoveWindow(state->list, pad, y, width, list_h, TRUE);
        RECT list_client{};
        GetClientRect(state->list, &list_client);
        const int list_w = std::max(0, static_cast<int>(list_client.right) - MulDiv(4, dpi, 96));
        ListView_SetColumnWidth(state->list, 0, list_w / 2);
        ListView_SetColumnWidth(state->list, 1, list_w - list_w / 2);
    }
    y += list_h + MulDiv(8, dpi, 96);
    if (state->from_label) {
        MoveWindow(state->from_label, pad, y + MulDiv(4, dpi, 96), label_w, edit_h, TRUE);
    }
    if (state->from) {
        MoveWindow(state->from, pad + label_w, y, width - label_w, edit_h, TRUE);
    }
    y += edit_h + MulDiv(6, dpi, 96);
    if (state->to_label) {
        MoveWindow(state->to_label, pad, y + MulDiv(4, dpi, 96), label_w, edit_h, TRUE);
    }
    if (state->to) {
        MoveWindow(state->to, pad + label_w, y, width - label_w, edit_h, TRUE);
    }
    y += edit_h + MulDiv(8, dpi, 96);
    const int add_w = MulDiv(120, dpi, 96);
    const int remove_w = MulDiv(90, dpi, 96);
    const int defaults_w = MulDiv(140, dpi, 96);
    const int gap = MulDiv(8, dpi, 96);
    if (state->add) {
        MoveWindow(state->add, pad, y, add_w, button_h, TRUE);
    }
    if (state->remove) {
        MoveWindow(state->remove, pad + add_w + gap, y, remove_w, button_h, TRUE);
    }
    if (state->defaults) {
        MoveWindow(state->defaults, pad + add_w + gap + remove_w + gap, y, defaults_w, button_h, TRUE);
    }
    y += button_h + MulDiv(8, dpi, 96);
    place(state->path_label, path_h);
    place(state->path, path_h);
    const int save_w = MulDiv(90, dpi, 96);
    const int ini_w = MulDiv(150, dpi, 96);
    const int close_w = MulDiv(90, dpi, 96);
    if (state->save) {
        MoveWindow(state->save, pad, y, save_w, button_h, TRUE);
    }
    if (state->edit_ini) {
        MoveWindow(state->edit_ini, pad + save_w + gap, y, ini_w, button_h, TRUE);
    }
    if (state->close_btn) {
        MoveWindow(state->close_btn, pad + save_w + gap + ini_w + gap, y, close_w, button_h, TRUE);
    }
    y += button_h + MulDiv(8, dpi, 96);
    if (state->status) {
        MoveWindow(state->status, pad, y, width, status_h, TRUE);
    }
}

LRESULT CALLBACK SettingsProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    auto* state = reinterpret_cast<SettingsState*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));
    switch (msg) {
        case WM_CREATE: {
            auto* created = reinterpret_cast<CREATESTRUCTW*>(lp);
            state = reinterpret_cast<SettingsState*>(created->lpCreateParams);
            SetWindowLongPtrW(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(state));
            state->dpi = DpiOf(hwnd);
            const DWORD wrap = SS_LEFT | SS_NOPREFIX | SS_EDITCONTROL;
            state->intro1 = Child(hwnd, L"STATIC",
                                  L"These are the defaults for the check window. A single clean can use a different choice without saving.",
                                  wrap, 0, 0);
            state->intro2 = Child(hwnd, L"STATIC",
                                  L"SaniPaste stores them in sanipaste.ini, next to the program. It does not write to the registry.",
                                  wrap, 0, 0);
            state->chk_typo = Child(hwnd, L"BUTTON",
                                    L"Replace typographic punctuation with plain ASCII", BS_AUTOCHECKBOX | WS_TABSTOP, 0,
                                    IDC_SET_TYPO);
            state->chk_md = Child(hwnd, L"BUTTON", L"Strip leftover markdown", BS_AUTOCHECKBOX | WS_TABSTOP, 0,
                                  IDC_SET_MARKDOWN);
            state->chk_apply = Child(hwnd, L"BUTTON", L"Apply custom replacements (arrows, math, auto-correct)",
                                     BS_AUTOCHECKBOX | WS_TABSTOP, 0, IDC_SET_APPLY);
            state->theme_label = Child(hwnd, L"STATIC", L"Theme", SS_LEFT | SS_NOPREFIX, 0, 0);
            state->theme = Child(hwnd, L"COMBOBOX", L"",
                                 CBS_DROPDOWNLIST | CBS_HASSTRINGS | WS_TABSTOP | WS_VSCROLL, 0, IDC_SET_THEME);
            SendMessageW(state->theme, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"System"));
            SendMessageW(state->theme, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Light"));
            SendMessageW(state->theme, CB_ADDSTRING, 0, reinterpret_cast<LPARAM>(L"Dark"));
            state->rules_label = Child(hwnd, L"STATIC", L"Custom replacements", SS_LEFT | SS_NOPREFIX, 0, 0);
            state->list = Child(hwnd, WC_LISTVIEWW, L"",
                                LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_TABSTOP | WS_BORDER, 0,
                                IDC_SET_LIST);
            ListView_SetExtendedListViewStyle(state->list, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
            LVCOLUMNW column{};
            column.mask = LVCF_TEXT | LVCF_WIDTH;
            column.pszText = const_cast<wchar_t*>(L"Replace");
            column.cx = 200;
            ListView_InsertColumn(state->list, 0, &column);
            column.pszText = const_cast<wchar_t*>(L"With");
            ListView_InsertColumn(state->list, 1, &column);
            HookRuleHeader(state->list);
            state->from_label = Child(hwnd, L"STATIC", L"Replace:", SS_LEFT | SS_NOPREFIX, 0, 0);
            state->from = Child(hwnd, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP | WS_BORDER, 0, IDC_SET_FROM);
            state->to_label = Child(hwnd, L"STATIC", L"With:", SS_LEFT | SS_NOPREFIX, 0, 0);
            state->to = Child(hwnd, L"EDIT", L"", ES_AUTOHSCROLL | WS_TABSTOP | WS_BORDER, 0, IDC_SET_TO);
            state->add = Child(hwnd, L"BUTTON", L"&Add / Update", WS_TABSTOP, 0, IDC_SET_ADD);
            state->remove = Child(hwnd, L"BUTTON", L"&Remove", WS_TABSTOP, 0, IDC_SET_REMOVE);
            state->defaults = Child(hwnd, L"BUTTON", L"Restore &defaults", WS_TABSTOP, 0, IDC_SET_DEFAULTS);
            state->path_label = Child(hwnd, L"STATIC", L"Settings file", SS_LEFT | SS_NOPREFIX, 0, 0);
            state->path = Child(hwnd, L"STATIC", g_ini.wstring().c_str(), SS_LEFT | SS_NOPREFIX | SS_PATHELLIPSIS, 0, 0);
            state->save = Child(hwnd, L"BUTTON", L"&Save", WS_TABSTOP | BS_DEFPUSHBUTTON, 0, IDC_SET_SAVE);
            state->edit_ini = Child(hwnd, L"BUTTON", L"Edit &whitelist...", WS_TABSTOP, 0, IDC_SET_INI);
            state->close_btn = Child(hwnd, L"BUTTON", L"Close", WS_TABSTOP, 0, IDCANCEL);
            state->status = Child(hwnd, L"STATIC", L"", wrap, 0, IDC_SET_STATUS);
            state->font = MakeFont(state->dpi, 9, FW_NORMAL, L"Segoe UI");
            ApplyFont(state->intro1, state->font);
            ApplyFont(state->intro2, state->font);
            ApplyFont(state->chk_typo, state->font);
            ApplyFont(state->chk_md, state->font);
            ApplyFont(state->chk_apply, state->font);
            ApplyFont(state->theme_label, state->font);
            ApplyFont(state->theme, state->font);
            ApplyFont(state->rules_label, state->font);
            ApplyFont(state->list, state->font);
            ApplyFont(state->from_label, state->font);
            ApplyFont(state->from, state->font);
            ApplyFont(state->to_label, state->font);
            ApplyFont(state->to, state->font);
            ApplyFont(state->add, state->font);
            ApplyFont(state->remove, state->font);
            ApplyFont(state->defaults, state->font);
            ApplyFont(state->theme, state->font);
            ApplyFont(state->path_label, state->font);
            ApplyFont(state->path, state->font);
            ApplyFont(state->save, state->font);
            ApplyFont(state->edit_ini, state->font);
            ApplyFont(state->close_btn, state->font);
            ApplyFont(state->status, state->font);
            LoadSettingChecks(state);
            SendMessageW(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(g_icon_big));
            SendMessageW(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(g_icon_small));
            ApplyWindowTheme(hwnd);
            CenterClient(hwnd, MulDiv(680, state->dpi, 96), MulDiv(700, state->dpi, 96));
            return 0;
        }
        case WM_SIZE:
            LayoutSettings(hwnd);
            return 0;
        case WM_GETMINMAXINFO: {
            auto* limits = reinterpret_cast<MINMAXINFO*>(lp);
            const int dpi = state ? state->dpi : 96;
            limits->ptMinTrackSize.x = MulDiv(560, dpi, 96);
            limits->ptMinTrackSize.y = MulDiv(560, dpi, 96);
            return 0;
        }
        case WM_NOTIFY: {
            if (!state) {
                break;
            }
            auto* note = reinterpret_cast<NMHDR*>(lp);
            if (note && note->idFrom == IDC_SET_LIST && note->code == LVN_ITEMCHANGED) {
                ShowSelectedRule(state);
                return 0;
            }
            if (note && note->code == NM_CUSTOMDRAW && state->list &&
                note->hwndFrom == ListView_GetHeader(state->list)) {
                return PaintRuleHeader(reinterpret_cast<NMCUSTOMDRAW*>(lp));
            }
            break;
        }
        case WM_ERASEBKGND: {
            RECT client{};
            GetClientRect(hwnd, &client);
            FillRect(reinterpret_cast<HDC>(wp), &client, g_window_brush ? g_window_brush : GetSysColorBrush(COLOR_WINDOW));
            return 1;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN:
        case WM_CTLCOLORDLG:
            return ThemeCtlColor(reinterpret_cast<HDC>(wp), false);
        case WM_CTLCOLORLISTBOX:
        case WM_CTLCOLOREDIT:
            return ThemeCtlColor(reinterpret_cast<HDC>(wp), true);
        case WM_COMMAND: {
            if (!state) {
                break;
            }
            const int id = LOWORD(wp);
            if (id == IDC_SET_ADD) {
                ReplacementRule rule;
                std::wstring problem;
                if (!ReadRuleEdits(state, rule, problem)) {
                    SetWindowTextW(state->status, problem.c_str());
                    return 0;
                }
                int found = -1;
                for (size_t i = 0; i < state->rules.size(); ++i) {
                    if (state->rules[i].replace == rule.replace) {
                        found = static_cast<int>(i);
                        break;
                    }
                }
                if (found >= 0) {
                    state->rules[static_cast<size_t>(found)] = rule;
                } else if (state->rules.size() >= 200) {
                    SetWindowTextW(state->status, L"The list already has 200 rules.");
                    return 0;
                } else {
                    state->rules.push_back(rule);
                    found = static_cast<int>(state->rules.size() - 1);
                }
                FillRuleList(state);
                ListView_SetItemState(state->list, found, LVIS_SELECTED | LVIS_FOCUSED, LVIS_SELECTED | LVIS_FOCUSED);
                SetWindowTextW(state->status, L"Rule updated in this window. Save writes sanipaste.ini.");
                return 0;
            }
            if (id == IDC_SET_REMOVE) {
                const int index = SelectedRule(state);
                if (index < 0 || static_cast<size_t>(index) >= state->rules.size()) {
                    SetWindowTextW(state->status, L"Select a rule to remove.");
                    return 0;
                }
                state->rules.erase(state->rules.begin() + index);
                FillRuleList(state);
                SetWindowTextW(state->from, L"");
                SetWindowTextW(state->to, L"");
                SetWindowTextW(state->status, L"Rule removed in this window. Save writes sanipaste.ini.");
                return 0;
            }
            if (id == IDC_SET_DEFAULTS) {
                state->rules = DefaultReplacements();
                FillRuleList(state);
                SetWindowTextW(state->status, L"Built-in replacements restored in this window. Save writes sanipaste.ini.");
                return 0;
            }
            if (id == IDC_SET_SAVE) {
                std::string error;
                ThemeChoice theme = ThemeChoice::System;
                const LRESULT selected = SendMessageW(state->theme, CB_GETCURSEL, 0, 0);
                if (selected == 1) {
                    theme = ThemeChoice::Light;
                } else if (selected == 2) {
                    theme = ThemeChoice::Dark;
                }
                if (!SaveSettings(g_ini, Checked(state->chk_typo), Checked(state->chk_md), Checked(state->chk_apply),
                                  theme, state->rules, error)) {
                    SetWindowTextW(state->status, error.empty() ? L"Could not save sanipaste.ini." : ToWide(error).c_str());
                } else {
                    g_theme = theme;
                    ApplyAppearance();
                    if (g_report && IsWindow(g_report)) {
                        auto* report = reinterpret_cast<ReportState*>(GetWindowLongPtrW(g_report, GWLP_USERDATA));
                        if (report) {
                            FillPreview(report);
                        }
                    }
                    state->seeded = false;
                    SetWindowTextW(state->status, L"Saved sanipaste.ini.");
                }
                return 0;
            }
            if (id == IDC_SET_INI) {
                OpenIniFile(hwnd);
                return 0;
            }
            if (id == IDCANCEL) {
                DestroyWindow(hwnd);
                return 0;
            }
            break;
        }
        case WM_NCDESTROY:
            if (state) {
                if (state->font) {
                    DeleteObject(state->font);
                }
                delete state;
                SetWindowLongPtrW(hwnd, GWLP_USERDATA, 0);
            }
            if (g_settings == hwnd) {
                g_settings = nullptr;
            }
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void ShowReport(std::u32string text, std::u16string original, Config cfg, Analysis analysis) {
    if (g_report) {
        DestroyWindow(g_report);
        g_report = nullptr;
    }
    auto state = std::make_unique<ReportState>();
    state->text = std::move(text);
    state->original16 = std::move(original);
    state->whitelist = std::move(cfg.whitelist);
    state->replacements = std::move(cfg.replacements);
    state->warnings = std::move(cfg.warnings);
    state->findings = std::move(analysis.findings);
    state->default_typo = cfg.replace_typographic;
    state->default_markdown = cfg.strip_markdown;
    state->default_replacements = cfg.apply_replacements;
    state->display = BuildDisplay(state->text, state->findings);
    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"SaniPasteReport", L"SaniPaste",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT, 900, 700, nullptr,
                                nullptr, g_inst, state.get());
    if (!hwnd) {
        Warn(g_tray, L"Could not open the SaniPaste window.");
        return;
    }
    state.release();
    g_report = hwnd;
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);
}

void ShowSettings() {
    if (g_settings && IsWindow(g_settings)) {
        auto* state = reinterpret_cast<SettingsState*>(GetWindowLongPtrW(g_settings, GWLP_USERDATA));
        if (state) {
            LoadSettingChecks(state);
        }
        ShowWindow(g_settings, SW_SHOWNORMAL);
        SetForegroundWindow(g_settings);
        return;
    }
    auto state = std::make_unique<SettingsState>();
    HWND hwnd = CreateWindowExW(WS_EX_APPWINDOW, L"SaniPasteSettings", L"SaniPaste Settings",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, CW_USEDEFAULT, CW_USEDEFAULT,
                                680, 740, nullptr, nullptr, g_inst, state.get());
    if (!hwnd) {
        Warn(g_tray, L"Could not open Settings.");
        return;
    }
    state.release();
    g_settings = hwnd;
    ShowWindow(hwnd, SW_SHOWNORMAL);
    SetForegroundWindow(hwnd);
}

std::wstring PlainResult(const Config& cfg) {
    std::wstring text = L"No problems found. The clipboard text looks plain.";
    if (!cfg.warnings.empty()) {
        text += L"\n\nsanipaste.ini:\n";
        const size_t limit = std::min<size_t>(cfg.warnings.size(), 8);
        for (size_t i = 0; i < limit; ++i) {
            text += ToWide(cfg.warnings[i]);
            text += L"\n";
        }
    }
    return text;
}

void RunCheck() {
    if (g_busy) {
        return;
    }
    BusyFlag busy(g_busy);
    try {
        std::string ini_error;
        Config cfg = LoadOrCreateConfig(g_ini, ini_error);
        if (!ini_error.empty() && cfg.warnings.empty()) {
            cfg.warnings.push_back(ini_error);
        }
        std::u16string raw;
        std::wstring clip_error;
        if (!ReadClipboard(g_tray, raw, clip_error)) {
            Warn(g_tray, clip_error);
            return;
        }
        if (raw.empty()) {
            if (g_report) {
                DestroyWindow(g_report);
            }
            Info(g_tray, L"The clipboard has no text to check.");
            return;
        }
        std::u32string text = Utf16ToUtf32(raw);
        if (text.size() > kMaxCheckedCharacters) {
            Warn(g_tray, L"That clipboard text is longer than 2,000,000 characters, so SaniPaste did not check it.");
            return;
        }
        Analysis analysis = AnalyzeText(text, cfg.whitelist, cfg.replacements);
        if (analysis.findings.empty()) {
            if (g_report) {
                DestroyWindow(g_report);
            }
            Info(g_tray, PlainResult(cfg));
            return;
        }
        ShowReport(std::move(text), std::move(raw), std::move(cfg), std::move(analysis));
    } catch (const std::bad_alloc&) {
        Warn(g_tray, L"SaniPaste ran out of memory while checking the clipboard.");
    }
}

bool AddTrayIcon(HWND hwnd) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = hwnd;
    data.uID = 1;
    data.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    data.uCallbackMessage = WM_TRAY;
    data.hIcon = g_icon_small ? g_icon_small : LoadIconW(nullptr, IDI_APPLICATION);
    wcsncpy(data.szTip, L"SaniPaste - click to check the clipboard", 127);
    data.szTip[127] = L'\0';
    if (!Shell_NotifyIconW(NIM_ADD, &data)) {
        data.cbSize = NOTIFYICONDATA_V2_SIZE;
        if (!Shell_NotifyIconW(NIM_ADD, &data)) {
            return false;
        }
        g_tray_v4 = false;
        return true;
    }
    data.uVersion = NOTIFYICON_VERSION_4;
    g_tray_v4 = Shell_NotifyIconW(NIM_SETVERSION, &data) != FALSE;
    return true;
}

void RemoveTrayIcon(HWND hwnd) {
    NOTIFYICONDATAW data{};
    data.cbSize = sizeof(data);
    data.hWnd = hwnd;
    data.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &data);
}

void ShowTrayMenu(HWND hwnd, POINT point) {
    HMENU menu = CreatePopupMenu();
    if (!menu) {
        return;
    }
    AppendMenuW(menu, MF_STRING, CMD_CHECK, L"Check &clipboard");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CMD_SETTINGS, L"&Settings...");
    AppendMenuW(menu, MF_STRING, CMD_INI, L"Edit &whitelist file...");
    AppendMenuW(menu, MF_STRING, CMD_HELP, L"&Help");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CMD_ABOUT, L"&About SaniPaste");
    AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(menu, MF_STRING, CMD_EXIT, L"E&xit");
    SetForegroundWindow(hwnd);
    TrackPopupMenu(menu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, point.x, point.y, 0, hwnd, nullptr);
    PostMessageW(hwnd, WM_NULL, 0, 0);
    DestroyMenu(menu);
}

LRESULT CALLBACK TrayProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_TRAY) {
        const UINT event = LOWORD(lp);
        if (g_tray_v4) {
            if (event == NIN_SELECT || event == NIN_KEYSELECT) {
                RunCheck();
            } else if (event == WM_CONTEXTMENU) {
                POINT point{GET_X_LPARAM(wp), GET_Y_LPARAM(wp)};
                if (point.x == -1 && point.y == -1) {
                    GetCursorPos(&point);
                }
                ShowTrayMenu(hwnd, point);
            }
        } else if (event == WM_LBUTTONUP || event == WM_LBUTTONDBLCLK) {
            RunCheck();
        } else if (event == WM_RBUTTONUP || event == WM_CONTEXTMENU) {
            POINT point{};
            GetCursorPos(&point);
            ShowTrayMenu(hwnd, point);
        }
        return 0;
    }
    if (msg == g_taskbar_created) {
        AddTrayIcon(hwnd);
        return 0;
    }
    if (msg == WM_SETTINGCHANGE && g_theme == ThemeChoice::System) {
        ApplyAppearance();
        if (g_report && IsWindow(g_report)) {
            auto* report = reinterpret_cast<ReportState*>(GetWindowLongPtrW(g_report, GWLP_USERDATA));
            if (report) {
                FillPreview(report);
            }
        }
        return 0;
    }
    switch (msg) {
        case WM_COMMAND:
            switch (LOWORD(wp)) {
                case CMD_CHECK:
                    RunCheck();
                    return 0;
                case CMD_SETTINGS:
                    ShowSettings();
                    return 0;
                case CMD_INI:
                    OpenIniFile(hwnd);
                    return 0;
                case CMD_HELP:
                    OpenHelp(hwnd);
                    return 0;
                case CMD_ABOUT:
                    ShowAbout();
                    return 0;
                case CMD_EXIT:
                    DestroyWindow(hwnd);
                    return 0;
                default:
                    break;
            }
            break;
        case WM_ENDSESSION:
            RemoveTrayIcon(hwnd);
            return 0;
        case WM_DESTROY:
            RemoveTrayIcon(hwnd);
            if (g_report) {
                DestroyWindow(g_report);
            }
            if (g_settings) {
                DestroyWindow(g_settings);
            }
            PostQuitMessage(0);
            return 0;
        default:
            break;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

void EnableDpiAwareness() {
    using SetContext = BOOL(WINAPI*)(HANDLE);
    SetContext set_context = LoadUser32<SetContext>("SetProcessDpiAwarenessContext");
    if (set_context && set_context(reinterpret_cast<HANDLE>(static_cast<INT_PTR>(-4)))) {
        return;
    }
    using SetAware = BOOL(WINAPI*)();
    SetAware set_aware = LoadUser32<SetAware>("SetProcessDPIAware");
    if (set_aware) {
        set_aware();
    }
}

bool RegisterClasses() {
    WNDCLASSEXW tray{};
    tray.cbSize = sizeof(tray);
    tray.lpfnWndProc = TrayProc;
    tray.hInstance = g_inst;
    tray.lpszClassName = L"SaniPasteTray";
    tray.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    if (!RegisterClassExW(&tray)) {
        return false;
    }

    WNDCLASSEXW report{};
    report.cbSize = sizeof(report);
    report.style = CS_HREDRAW | CS_VREDRAW;
    report.lpfnWndProc = ReportProc;
    report.hInstance = g_inst;
    report.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    report.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
    report.lpszClassName = L"SaniPasteReport";
    report.hIcon = g_icon_big;
    report.hIconSm = g_icon_small;
    if (!RegisterClassExW(&report)) {
        return false;
    }

    WNDCLASSEXW settings = report;
    settings.lpfnWndProc = SettingsProc;
    settings.lpszClassName = L"SaniPasteSettings";
    return RegisterClassExW(&settings) != 0;
}

HICON LoadAppIcon(int cx, int cy) {
    return static_cast<HICON>(LoadImageW(g_inst, MAKEINTRESOURCEW(SANIPASTE_ICON_ID), IMAGE_ICON, cx, cy, LR_DEFAULTCOLOR));
}

}  // namespace

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int) {
    g_inst = inst;
    EnableDpiAwareness();

    HANDLE mutex = CreateMutexW(nullptr, FALSE, L"Local\\PrimeCrew.SaniPaste");
    if (!mutex) {
        MessageBoxW(nullptr, L"SaniPaste could not start.", L"SaniPaste", MB_OK | MB_ICONWARNING);
        return 1;
    }
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        MessageBoxW(nullptr, L"SaniPaste is already running in the notification area.", L"SaniPaste",
                    MB_OK | MB_ICONINFORMATION);
        CloseHandle(mutex);
        return 0;
    }

    g_ini = IniPath();
    std::string ini_error;
    const Config startup = LoadOrCreateConfig(g_ini, ini_error);
    g_theme = startup.theme;
    ApplyAppearance();

    const int small = GetSystemMetrics(SM_CXSMICON);
    const int big = GetSystemMetrics(SM_CXICON);
    g_icon_small = LoadAppIcon(small > 0 ? small : 16, small > 0 ? small : 16);
    g_icon_big = LoadAppIcon(big > 0 ? big : 32, big > 0 ? big : 32);
    g_own_icon_small = g_icon_small != nullptr;
    g_own_icon_big = g_icon_big != nullptr;
    if (!g_icon_small) {
        g_icon_small = LoadIconW(nullptr, IDI_APPLICATION);
    }
    if (!g_icon_big) {
        g_icon_big = LoadIconW(nullptr, IDI_APPLICATION);
    }

    INITCOMMONCONTROLSEX controls{sizeof(controls), ICC_STANDARD_CLASSES | ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&controls);
    g_msftedit = LoadLibraryW(L"Msftedit.dll");
    g_taskbar_created = RegisterWindowMessageW(L"TaskbarCreated");

    if (!RegisterClasses()) {
        MessageBoxW(nullptr, L"SaniPaste could not start.", L"SaniPaste", MB_OK | MB_ICONWARNING);
        CloseHandle(mutex);
        return 1;
    }
    g_tray = CreateWindowExW(0, L"SaniPasteTray", L"SaniPaste", WS_POPUP, 0, 0, 0, 0, nullptr, nullptr, g_inst, nullptr);
    if (!g_tray || !AddTrayIcon(g_tray)) {
        MessageBoxW(nullptr, L"SaniPaste could not add its notification icon.", L"SaniPaste", MB_OK | MB_ICONWARNING);
        if (g_tray) {
            DestroyWindow(g_tray);
        }
        CloseHandle(mutex);
        return 1;
    }
    ApplyWindowTheme(g_tray);
    if (!ini_error.empty()) {
        Warn(g_tray, ToWide(ini_error));
    }

    MSG message{};
    int code = 0;
    while (true) {
        const BOOL got = GetMessageW(&message, nullptr, 0, 0);
        if (got == 0) {
            code = static_cast<int>(message.wParam);
            break;
        }
        if (got < 0) {
            code = 1;
            break;
        }
        if (g_report && IsWindow(g_report) && IsDialogMessageW(g_report, &message)) {
            continue;
        }
        if (g_settings && IsWindow(g_settings) && IsDialogMessageW(g_settings, &message)) {
            continue;
        }
        TranslateMessage(&message);
        DispatchMessageW(&message);
    }

    if (g_own_icon_small) {
        DestroyIcon(g_icon_small);
    }
    if (g_own_icon_big) {
        DestroyIcon(g_icon_big);
    }
    if (g_msftedit) {
        FreeLibrary(g_msftedit);
    }
    CloseHandle(mutex);
    return code;
}

/**
 * @file    settings.cpp
 * @brief   The user settings: defaults and loading/saving the INI file.
 * @ingroup mod_settings
 */
#include "settings.h"
#include "timefmt.h"
#include "dpi.h"

Settings g;
std::wstring g_iniPath;

/**
 * @brief  Remove leading and trailing white space from a string, in place.
 *
 * @param[in,out] s  NUL-terminated string to trim.
 * Output: none (void).
 */
void TrimInPlace(wchar_t* s)
{
    wchar_t* start = s;
    while (*start == L' ' || *start == L'\t' || *start == L'\r' || *start == L'\n') ++start;
    size_t len = wcslen(start);
    while (len > 0 && (start[len - 1] == L' ' || start[len - 1] == L'\t' ||
                       start[len - 1] == L'\r' || start[len - 1] == L'\n')) --len;
    if (start != s) memmove(s, start, len * sizeof(wchar_t));
    s[len] = 0;
}

/**
 * @brief  Load the built-in default values into the global settings structure.
 *
 * Used at start-up before the INI file is read, so any key missing from the
 * INI file keeps a sensible value.
 *
 * Output: nothing is returned; the global Settings object @c g is filled in.
 */
void SetDefaults()
{
    wcscpy(g.fontName, L"Arial");
    g.fontSize    = 100;
    g.showMet     = true;
    g.metScale    = 100;
    g.gmtAdjust   = 0;
    memset(&g.launch, 0, sizeof(g.launch));
    g.launch.wYear = 2026; g.launch.wMonth = 1; g.launch.wDay = 1;   // 2026-01-01 00:00:00 GMT
    g.autoFit     = false;
    g.showSeconds = true;
    g.useLocal    = false;
    g.use24h      = false;
    g.textColor   = RGB(255, 255, 255);
    g.sepColor    = RGB(204, 204, 204);       // 80% white
    g.pingEnabled = false;
    wcscpy(g.address, L"8.8.8.8");
    g.intervalSec = 30;
    g.onColor     = RGB(0, 100, 0);
    g.offColor    = RGB(139, 0, 0);
    g.bgColor     = RGB(0, 0, 0);
    g.winX = g.winY = 0;
    g.winW = g.winH = 0;
    g.winDpi      = 96;
    g.maximized   = false;
    g.showPanel   = true;
    g.saveOnExit  = false;
    g.centerOffscreen = true;
    g.startFullscreen = false;
}

// ---------------------------------------------------------------- INI access
/**
 * @brief  Read a string value from the application's INI file.
 *
 * @param[in] sec   INI section name (e.g. L"Clock").
 * @param[in] key   Key name within the section.
 * @param[in] def   Default returned when the key does not exist.
 * @return The value read from the INI file, or @p def if not present
 *         (values are limited to 511 characters).
 */
static std::wstring GetIniStr(const wchar_t* sec, const wchar_t* key, const wchar_t* def)
{
    wchar_t buf[512];
    GetPrivateProfileStringW(sec, key, def, buf, 512, g_iniPath.c_str());
    return buf;
}

/**
 * @brief  Read an integer value from the INI file.
 *
 * @param[in] sec   INI section name.
 * @param[in] key   Key name within the section.
 * @param[in] def   Default returned if the key is missing or not numeric.
 * @return The parsed integer, or @p def.
 */
static int GetIniInt(const wchar_t* sec, const wchar_t* key, int def)
{
    std::wstring s = GetIniStr(sec, key, L"");
    if (s.empty()) return def;
    wchar_t* e = nullptr;
    long v = wcstol(s.c_str(), &e, 10);
    return (e == s.c_str()) ? def : (int)v;
}

/**
 * @brief  Read a boolean value from the INI file.
 *
 * A value starting with 1, t, T, y or Y is true; one starting with 0, f, F, n
 * or N is false.
 *
 * @param[in] sec   INI section name.
 * @param[in] key   Key name within the section.
 * @param[in] def   Default returned if the key is missing or unrecognized.
 * @return The boolean value, or @p def.
 */
static bool GetIniBool(const wchar_t* sec, const wchar_t* key, bool def)
{
    std::wstring s = GetIniStr(sec, key, L"");
    if (s.empty()) return def;
    wchar_t c = s[0];
    if (c == L'1' || c == L't' || c == L'T' || c == L'y' || c == L'Y') return true;
    if (c == L'0' || c == L'f' || c == L'F' || c == L'n' || c == L'N') return false;
    return def;
}

/**
 * @brief  Read a color stored as "#RRGGBB" from the INI file.
 *
 * @param[in] sec   INI section name.
 * @param[in] key   Key name within the section.
 * @param[in] def   Default returned if the key is missing or malformed.
 * @return The color as a COLORREF, or @p def.
 */
static COLORREF GetIniColor(const wchar_t* sec, const wchar_t* key, COLORREF def)
{
    std::wstring s = GetIniStr(sec, key, L"");
    if (s.size() >= 7 && s[0] == L'#') {
        wchar_t* e = nullptr;
        unsigned long v = wcstoul(s.c_str() + 1, &e, 16);
        if (e != s.c_str() + 1)
            return RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
    }
    return def;
}

/**
 * @brief  Write a string value to the INI file.
 *
 * @param[in] sec   INI section name.
 * @param[in] key   Key name within the section.
 * @param[in] val   String to store.
 * @return true if the value was written; false on failure.
 */
static bool PutIni(const wchar_t* sec, const wchar_t* key, const wchar_t* val)
{
    return WritePrivateProfileStringW(sec, key, val, g_iniPath.c_str()) != FALSE;
}

/**
 * @brief  Write an integer value to the INI file (decimal).
 *
 * @param[in] sec   INI section name.
 * @param[in] key   Key name within the section.
 * @param[in] v     Integer to store.
 * @return true if the value was written; false on failure.
 */
static bool PutIniInt(const wchar_t* sec, const wchar_t* key, int v)
{
    wchar_t b[32]; _snwprintf(b, 32, L"%d", v); b[31] = 0; return PutIni(sec, key, b);
}

/**
 * @brief  Write a boolean value to the INI file as 1 or 0.
 *
 * @param[in] sec   INI section name.
 * @param[in] key   Key name within the section.
 * @param[in] v     Boolean to store.
 * @return true if the value was written; false on failure.
 */
static bool PutIniBool(const wchar_t* sec, const wchar_t* key, bool v)
{
    return PutIni(sec, key, v ? L"1" : L"0");
}

/**
 * @brief  Write a color to the INI file in "#RRGGBB" form.
 *
 * @param[in] sec   INI section name.
 * @param[in] key   Key name within the section.
 * @param[in] c     Color to store.
 * @return true if the value was written; false on failure.
 */
static bool PutIniColor(const wchar_t* sec, const wchar_t* key, COLORREF c)
{
    wchar_t b[16];
    _snwprintf(b, 16, L"#%02X%02X%02X", GetRValue(c), GetGValue(c), GetBValue(c)); b[15] = 0;
    return PutIni(sec, key, b);
}

/**
 * @brief  Load all settings from the INI file into the global Settings object.
 *
 * Reads the [Clock], [Ping] and [Application] sections.  Missing or invalid
 * keys leave the current value unchanged; numeric values are range-checked.
 *
 * @return true if the INI file exists and was read; false if it was not found
 *         (settings are then left unchanged).
 */
bool LoadSettings()
{
    if (GetFileAttributesW(g_iniPath.c_str()) == INVALID_FILE_ATTRIBUTES) return false;

    // [Clock]
    std::wstring f = GetIniStr(L"Clock", L"FontName", g.fontName);
    if (!f.empty()) { wcsncpy(g.fontName, f.c_str(), LF_FACESIZE - 1); g.fontName[LF_FACESIZE - 1] = 0; }
    g.fontSize    = Clamp(GetIniInt(L"Clock", L"FontSize", g.fontSize), MIN_FONT, MAX_FONT);
    g.showMet     = GetIniBool(L"Clock", L"ShowMET", g.showMet);
    g.metScale    = Clamp(GetIniInt(L"Clock", L"METScalePercent", g.metScale), MIN_MET_PCT, MAX_MET_PCT);
    g.gmtAdjust   = Clamp(GetIniInt(L"Clock", L"GMTAdjustSeconds", g.gmtAdjust), MIN_GMT_ADJ, MAX_GMT_ADJ);
    {
        SYSTEMTIME lt;
        if (ParseLaunchTime(GetIniStr(L"Clock", L"LaunchTime", L"").c_str(), &lt)) g.launch = lt;
    }
    g.autoFit     = GetIniBool(L"Clock", L"AutoFit", g.autoFit);
    g.showSeconds = GetIniBool(L"Clock", L"ShowSeconds", g.showSeconds);
    g.useLocal    = GetIniBool(L"Clock", L"LocalTime", g.useLocal);
    g.use24h      = GetIniBool(L"Clock", L"Use24Hour", g.use24h);
    g.textColor   = GetIniColor(L"Clock", L"TextColor", g.textColor);
    g.sepColor    = GetIniColor(L"Clock", L"SeparatorColor", g.sepColor);

    // [Ping]
    g.pingEnabled = GetIniBool(L"Ping", L"Enabled", g.pingEnabled);
    std::wstring a = GetIniStr(L"Ping", L"Address", g.address);
    if (!a.empty()) {
        wcsncpy(g.address, a.c_str(), ADDR_CHARS - 1);
        g.address[ADDR_CHARS - 1] = 0;
        TrimInPlace(g.address);
    }
    g.intervalSec = Clamp(GetIniInt(L"Ping", L"IntervalSeconds", g.intervalSec), MIN_INTERVAL, MAX_INTERVAL);
    g.onColor     = GetIniColor(L"Ping", L"OnlineColor", g.onColor);
    g.offColor    = GetIniColor(L"Ping", L"OfflineColor", g.offColor);

    // [Application]
    g.bgColor    = GetIniColor(L"Application", L"BackgroundColor", g.bgColor);
    g.showPanel  = GetIniBool(L"Application", L"ShowControls", g.showPanel);
    g.saveOnExit = GetIniBool(L"Application", L"SaveOnExit", g.saveOnExit);
    g.centerOffscreen = GetIniBool(L"Application", L"CenterIfOffScreen", g.centerOffscreen);
    g.startFullscreen = GetIniBool(L"Application", L"StartFullScreen", g.startFullscreen);
    g.maximized  = GetIniBool(L"Application", L"Maximized", g.maximized);
    int w = GetIniInt(L"Application", L"WindowWidth", 0);
    int h = GetIniInt(L"Application", L"WindowHeight", 0);
    // Size is stored in physical pixels together with the DPI it was saved at, so
    // it can be converted for whatever display the window opens on.  Files saved
    // by earlier versions have no WindowDPI key and are treated as 96 DPI.
    g.winDpi = Clamp(GetIniInt(L"Application", L"WindowDPI", 96), 48, 960);
    if (w >= 200 && h >= 120) {
        g.winW = w; g.winH = h;
        g.winX = GetIniInt(L"Application", L"WindowX", 0);
        g.winY = GetIniInt(L"Application", L"WindowY", 0);
    }
    return true;
}

/**
 * @brief  Save all settings to the INI file.
 *
 * The current window placement (restored position/size and maximized state) is
 * captured first, then every setting is written to the [Clock], [Ping] and
 * [Application] sections.
 *
 * @return true if every value was written successfully; false otherwise.
 */
bool SaveSettings()
{
    WINDOWPLACEMENT wp = {}; wp.length = sizeof(wp);
    if (g_hwnd && GetRestoredPlacement(&wp)) {
        g.winX = wp.rcNormalPosition.left;
        g.winY = wp.rcNormalPosition.top;
        g.winW = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
        g.winH = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
        g.winDpi = (int)g_dpi;
        g.maximized = (wp.showCmd == SW_SHOWMAXIMIZED) || (wp.flags & WPF_RESTORETOMAXIMIZED);
    }

    bool ok = true;
    ok &= PutIni    (L"Clock", L"FontName",    g.fontName);
    ok &= PutIniInt (L"Clock", L"FontSize",    g.fontSize);
    ok &= PutIniBool(L"Clock", L"ShowMET",     g.showMet);
    ok &= PutIniInt (L"Clock", L"METScalePercent", g.metScale);
    ok &= PutIniInt (L"Clock", L"GMTAdjustSeconds", g.gmtAdjust);
    {
        wchar_t lt[32]; FormatLaunchTime(g.launch, lt, 32);
        ok &= PutIni(L"Clock", L"LaunchTime", lt);
    }
    ok &= PutIniBool(L"Clock", L"AutoFit",     g.autoFit);
    ok &= PutIniBool(L"Clock", L"ShowSeconds", g.showSeconds);
    ok &= PutIniBool(L"Clock", L"LocalTime", g.useLocal);
    ok &= PutIniBool(L"Clock", L"Use24Hour",   g.use24h);
    ok &= PutIniColor(L"Clock", L"TextColor",  g.textColor);
    ok &= PutIniColor(L"Clock", L"SeparatorColor", g.sepColor);

    ok &= PutIniBool(L"Ping", L"Enabled",         g.pingEnabled);
    ok &= PutIni    (L"Ping", L"Address",         g.address);
    ok &= PutIniInt (L"Ping", L"IntervalSeconds", g.intervalSec);
    ok &= PutIniColor(L"Ping", L"OnlineColor",    g.onColor);
    ok &= PutIniColor(L"Ping", L"OfflineColor",   g.offColor);

    ok &= PutIniInt (L"Application", L"WindowX",         g.winX);
    ok &= PutIniInt (L"Application", L"WindowY",         g.winY);
    ok &= PutIniInt (L"Application", L"WindowWidth",     g.winW);
    ok &= PutIniInt (L"Application", L"WindowHeight",    g.winH);
    ok &= PutIniInt (L"Application", L"WindowDPI",       g.winDpi);
    ok &= PutIniBool(L"Application", L"Maximized",       g.maximized);
    ok &= PutIniColor(L"Application", L"BackgroundColor", g.bgColor);
    ok &= PutIniBool(L"Application", L"ShowControls",    g.showPanel);
    ok &= PutIniBool(L"Application", L"SaveOnExit",      g.saveOnExit);
    ok &= PutIniBool(L"Application", L"CenterIfOffScreen", g.centerOffscreen);
    ok &= PutIniBool(L"Application", L"StartFullScreen", g.startFullscreen);
    return ok;
}

/**
 * @file    PCDServerStatus.cpp
 * @brief   Large-format clock with an IPv4 / host-name ping monitor for Windows (MinGW-w64).
 *
 * @details
 * PCDServerStatus shows the current local time in a very large font centered in
 * the application window.  The user can choose the font, its size (or have it
 * auto-fit the window), the text color and the window background color.  The
 * time can be shown with or without seconds, in 12-hour or 24-hour format.
 *
 * An optional ping monitor sends an ICMP echo request to a configurable IPv4
 * address or host name (resolved to IPv4 before each ping) at a configurable
 * interval, displays the result (ON-LINE / OFF-LINE),
 * counts down to the next ping, and switches the window background to a
 * user-selected color depending on whether the last ping succeeded.
 *
 * The program is per-monitor DPI aware: all layout dimensions are written for
 * 96 DPI (100% scaling) and scaled to the display's DPI, so the window looks the
 * same size and stays sharp on high-DPI displays, and adapts when it is moved
 * between monitors with different scaling.  The clock font size is stored in
 * 96-DPI pixels, and the window size together with the DPI it was saved at.
 *
 * All settings can be saved to, and restored from, PCDServerStatus.ini (located
 * next to the executable).  The file uses three sections:
 *   - [Clock]       font, size, text color, seconds, 12/24-hour, auto-fit
 *   - [Ping]        enable, address, interval, online/offline background colors
 *   - [Application] window position/size, background color, UI options
 *
 * @par Build (MinGW-w64, from an MSYS2 / MinGW shell)
 * Simply run @c make (see the Makefile; @c make @c help lists the other
 * targets).  The equivalent manual commands follow.
 *
 * The application icon (PCDServerStatus.ico) is embedded through the resource
 * script PCDServerStatus.rc, which must be compiled first and linked in:
 * @code
 * windres PCDServerStatus.rc -O coff -o PCDServerStatus_res.o
 * g++ -std=c++17 -O2 -mwindows -static -static-libgcc -static-libstdc++
 *     PCDServerStatus.cpp PCDServerStatus_res.o -o PCDServerStatus.exe
 *     -lcomctl32 -lcomdlg32 -lgdi32 -liphlpapi -lws2_32
 * @endcode
 * The program still builds and runs without the resource object; it then falls
 * back to the standard Windows application icon.
 *
 * @note Requires Windows 7 or later (Win32 API level 0x0601 is targeted).
 */

#ifndef _WIN32_WINNT
/** Minimum Windows version targeted (0x0601 = Windows 7 API level). */
#define _WIN32_WINNT 0x0601
#endif
#ifndef WINVER
/** Windows version used by the SDK headers (0x0601 = Windows 7 API level). */
#define WINVER 0x0601
#endif
#ifndef UNICODE
/** Build the Win32 API calls in their wide-character (Unicode) form. */
#define UNICODE
#endif
#ifndef _UNICODE
/** Build the C runtime calls in their wide-character (Unicode) form. */
#define _UNICODE
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <string>
#include <vector>

// ---------------------------------------------------------------- constants

/** Application name; used as the title of message boxes. */
static const wchar_t* APP_NAME   = L"PCDServerStatus";

/** Resource ID of the application icon; must match the ID in PCDServerStatus.rc. */
static const int   IDI_APPICON   = 1;

/**
 * Enlargement of the control panel (group boxes, controls and their text), in
 * percent.  All panel dimensions are written for 100% and multiplied by this,
 * on top of the DPI scaling, for readability on high-DPI monitors.
 */
static const int   UI_ZOOM_PCT   = 150;

/** Height of the control panel at the bottom of the window, in pixels (before UI_ZOOM_PCT). */
static const int   PANEL_H       = 144;

/** Width of the control panel's controls, in pixels (before UI_ZOOM_PCT; the panel is centered). */
static const int   PANEL_W       = 770;

/** Height of the ping status strip drawn under the clock, in pixels. */
static const int   STATUS_H      = 28;

/** Smallest permitted clock font height, in pixels. */
static const int   MIN_FONT      = 8;

/** Largest permitted clock font height, in pixels. */
static const int   MAX_FONT      = 2000;

/** Shortest permitted ping interval, in seconds. */
static const int   MIN_INTERVAL  = 1;

/** Longest permitted ping interval, in seconds (24 hours). */
static const int   MAX_INTERVAL  = 86400;

/** Time to wait for an ICMP echo reply before the ping counts as failed, in ms. */
static const DWORD PING_TIMEOUT  = 3000;

/** Size of the address buffer, in characters including the terminator (a DNS
 *  host name is at most 253 characters). */
static const int   ADDR_CHARS    = 256;

/** Identifier of the periodic user-interface refresh timer. */
static const UINT  TIMER_ID      = 1;

/** Period of the user-interface refresh timer, in milliseconds. */
static const UINT  TIMER_MS      = 250;

/**
 * Private window message posted by the ping thread when a ping finishes.
 * wParam = (generation << 1) | success flag; lParam = round-trip time in ms.
 */
static const UINT  WM_PING_DONE  = WM_APP + 1;

/** Identifiers of the child controls in the control panel. */
enum ControlId {
    CID_FONT = 101,   ///< Font selection combo box.
    CID_SIZE,         ///< Font size edit box.
    CID_SIZE_UD,      ///< Font size spin (up/down) control.
    CID_AUTOFIT,      ///< "Auto-fit to window" check box.
    CID_TEXTCOLOR,    ///< Text color button.
    CID_BGCOLOR,      ///< Background color button.
    CID_SECONDS,      ///< "Show seconds" check box.
    CID_H12,          ///< "12-hour" radio button.
    CID_H24,          ///< "24-hour" radio button.
    CID_PING_EN,      ///< "Enable ping" check box.
    CID_ADDR,         ///< Host name / IPv4 address edit box.
    CID_INTERVAL,     ///< Ping interval edit box (seconds).
    CID_INT_UD,       ///< Ping interval spin (up/down) control.
    CID_PINGNOW,      ///< "Ping now" button.
    CID_ONCOLOR,      ///< Online background color button.
    CID_OFFCOLOR,     ///< Offline background color button.
    CID_SAVE,         ///< "Save settings" button.
    CID_LOAD,         ///< "Load settings" button.
    CID_STATUS,       ///< Ping status label.
    CID_COUNTDOWN     ///< Next-ping countdown label.
};

/** Identifiers of the menu commands. */
enum MenuId {
    IDM_SAVE = 201,   ///< File > Save Settings.
    IDM_LOAD,         ///< File > Load Settings.
    IDM_AUTOSAVE,     ///< File > Save Settings on Exit (toggle).
    IDM_EXIT,         ///< File > Exit.
    IDM_SHOWPANEL     ///< View > Show Controls (toggle).
};

/** Result of the most recent ping operation. */
enum PingState {
    PS_UNKNOWN,       ///< No result yet (or ping just restarted).
    PS_ONLINE,        ///< The last ping received a reply.
    PS_OFFLINE,       ///< The last ping timed out or failed.
    PS_INVALID        ///< The configured text is neither an IPv4 address nor a valid host name.
};

// ----------------------------------------------------------------- settings

/**
 * All user-configurable settings.  These are what is saved to and loaded from
 * the INI file; the comments show the INI section each member belongs to.
 */
struct Settings {
    // [Clock]
    wchar_t  fontName[LF_FACESIZE]; ///< Typeface name used for the time display.
    int      fontSize;              ///< Font height in 96-DPI pixels (MIN_FONT..MAX_FONT); scaled by the display DPI when drawn.
    bool     autoFit;               ///< true: size the text to fit the window.
    bool     showSeconds;           ///< true: include seconds in the time.
    bool     use24h;                ///< true: 24-hour time; false: 12-hour with AM/PM.
    COLORREF textColor;             ///< Color of the time text.
    // [Ping]
    bool     pingEnabled;           ///< true: ping monitoring is active.
    wchar_t  address[ADDR_CHARS];   ///< Host name or IPv4 address (dotted-quad) to ping.
    int      intervalSec;           ///< Seconds between pings (MIN_INTERVAL..MAX_INTERVAL).
    COLORREF onColor;               ///< Window background when the last ping succeeded.
    COLORREF offColor;              ///< Window background when the last ping failed.
    // [Application]
    COLORREF bgColor;               ///< Normal window background (ping off or no result yet).
    int      winX;                  ///< Restored window left edge, screen coordinates.
    int      winY;                  ///< Restored window top edge, screen coordinates.
    int      winW;                  ///< Restored window width in physical pixels at winDpi.
    int      winH;                  ///< Restored window height in physical pixels at winDpi.
    int      winDpi;                ///< DPI the window size was saved at (96 = 100% scaling).
    bool     maximized;             ///< true: window was maximized.
    bool     showPanel;             ///< true: the control panel is visible.
    bool     saveOnExit;            ///< true: save settings automatically on exit.
};

/** The current (live) settings. */
static Settings g;

// ------------------------------------------------------------------ globals

/** Handle of this application instance. */
static HINSTANCE    g_hInst;

/** Handle of the main window. */
static HWND         g_hwnd;

/** Handle of the main window's menu bar. */
static HMENU        g_hMenu;

/** Font used by the control panel, sized for the current DPI (see RebuildGuiFont()). */
static HFONT        g_guiFont;

/** Full path of the INI file (the executable's path with an .ini extension). */
static std::wstring g_iniPath;

/** Signature of the last painted state (time|countdown|status); used to
 *  repaint only when something visible has changed. */
static std::wstring g_lastSig;

/** Custom colors remembered by the Windows color chooser dialog. */
static COLORREF     g_custom[16];

/** true while the program itself is changing controls, so that their change
 *  notifications are ignored. */
static bool      g_updating   = false;

/** Set when auto-fit changed the font size during painting, so the size
 *  control can be updated once painting has finished. */
static bool      g_fitChanged = false;

/** Result of the most recent ping. */
static PingState g_state      = PS_UNKNOWN;

/** Round-trip time of the last successful ping, in milliseconds. */
static DWORD     g_rtt        = 0;

/** true while a ping is in progress on the worker thread. */
static bool      g_pingBusy   = false;

/** Ping generation counter; results from an older generation (for example, an
 *  address that has since been changed) are discarded. */
static DWORD     g_pingGen    = 0;

/** Tick count (GetTickCount64(), in ms) at which the next ping is due. */
static ULONGLONG g_nextPing   = 0;

/** true if the last ping failed because the host name could not be resolved
 *  to an IPv4 address. */
static bool      g_unresolved = false;

/** IPv4 address (network byte order) the last ping was sent to; 0 if none. */
static DWORD     g_resolvedAddr = 0;

/** Layout record for one control in the control panel. */
struct Ctl {
    HWND h;    ///< Control window handle.
    int  x;    ///< Left edge, relative to the left of the control panel.
    int  y;    ///< Top edge, relative to the top of the control panel.
    int  w;    ///< Width in pixels.
    int  hh;   ///< Height in pixels.
    bool mv;   ///< true: LayoutControls() positions it; false: it follows a buddy window.
};

/** Layout records for every control in the control panel. */
static std::vector<Ctl> g_ctls;

/** Font selection combo box. */
static HWND g_hFont;

/** Font size edit box. */
static HWND g_hSize;

/** Font size spin control. */
static HWND g_hSizeUd;

/** Host name / IPv4 address edit box. */
static HWND g_hAddr;

/** Ping interval edit box. */
static HWND g_hInterval;

/** Ping interval spin control. */
static HWND g_hIntUd;

/** Ping status label. */
static HWND g_hStatus;

/** Next-ping countdown label. */
static HWND g_hCount;

/** "Ping now" button. */
static HWND g_hPingNow;

/** "Auto-fit to window" check box. */
static HWND g_hAutoFit;

/** "Show seconds" check box. */
static HWND g_hSeconds;

/** "12-hour" radio button. */
static HWND g_hH12;

/** "24-hour" radio button. */
static HWND g_hH24;

/** "Enable ping" check box. */
static HWND g_hPingEn;

// -------------------------------------------------------------- DPI support

/** The DPI at which every layout dimension in this file is written (100% scaling). */
static const int BASE_DPI = 96;

#ifndef WM_DPICHANGED
/** Sent to a window when the DPI of the monitor it is on changes (Windows 8.1+). */
#define WM_DPICHANGED 0x02E0
#endif

/** DPI of the monitor the main window is currently on (96 = 100%, 144 = 150%, ...). */
static UINT g_dpi = BASE_DPI;

/** true while a saved window placement is being applied, so that a resulting
 *  WM_DPICHANGED does not override the size that was just computed. */
static bool g_applyingPlacement = false;

/**
 * @brief  Convert a length written for 96 DPI into physical pixels at the
 *         current DPI.
 *
 * @param[in] v  Length in 96-DPI pixels.
 * @return @p v scaled by g_dpi / 96, rounded.
 */
static int Scale(int v)
{
    return MulDiv(v, (int)g_dpi, BASE_DPI);
}

/**
 * @brief  Convert a control-panel length written for 96 DPI into physical
 *         pixels, including the extra panel enlargement (UI_ZOOM_PCT).
 *
 * @param[in] v  Length in 96-DPI pixels at 100% panel size.
 * @return @p v scaled by (g_dpi / 96) * (UI_ZOOM_PCT / 100), rounded.
 */
static int UiScale(int v)
{
    return MulDiv(MulDiv(v, (int)g_dpi, BASE_DPI), UI_ZOOM_PCT, 100);
}

/**
 * @brief  Make the process DPI aware, so Windows does not bitmap-stretch it.
 *
 * Requests per-monitor-v2 awareness (Windows 10 1703+), falling back to
 * per-monitor (8.1) and finally system-DPI awareness (Vista+).  Must be called
 * before any window is created.
 * Output: none (void).
 */
static void EnableDpiAwareness()
{
    HMODULE user32 = GetModuleHandleW(L"user32.dll");

    typedef BOOL (WINAPI *SetContextFn)(HANDLE);
    SetContextFn setContext = user32
        ? (SetContextFn)GetProcAddress(user32, "SetProcessDpiAwarenessContext") : NULL;
    if (setContext) {
        if (setContext((HANDLE)(INT_PTR)-4)) return;      // PER_MONITOR_AWARE_V2
        if (setContext((HANDLE)(INT_PTR)-3)) return;      // PER_MONITOR_AWARE
    }

    typedef HRESULT (WINAPI *SetAwarenessFn)(int);
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        SetAwarenessFn setAwareness = (SetAwarenessFn)GetProcAddress(shcore, "SetProcessDpiAwareness");
        if (setAwareness && SUCCEEDED(setAwareness(2))) return;   // PROCESS_PER_MONITOR_DPI_AWARE
        FreeLibrary(shcore);
    }

    typedef BOOL (WINAPI *SetAwareFn)(void);
    SetAwareFn setAware = user32 ? (SetAwareFn)GetProcAddress(user32, "SetProcessDPIAware") : NULL;
    if (setAware) setAware();
}

/**
 * @brief  Get the DPI of the monitor a window is on.
 *
 * @param[in] hwnd  Window handle.
 * @return The window's DPI; 96 if it cannot be determined.
 */
static UINT GetWindowDpi(HWND hwnd)
{
    typedef UINT (WINAPI *GetDpiForWindowFn)(HWND);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    GetDpiForWindowFn fn = user32 ? (GetDpiForWindowFn)GetProcAddress(user32, "GetDpiForWindow") : NULL;
    if (fn) {
        UINT d = fn(hwnd);
        if (d) return d;
    }
    HDC dc = GetDC(NULL);
    int d = dc ? GetDeviceCaps(dc, LOGPIXELSX) : BASE_DPI;
    if (dc) ReleaseDC(NULL, dc);
    return d > 0 ? (UINT)d : (UINT)BASE_DPI;
}

/**
 * @brief  Get the effective DPI of a monitor.
 *
 * @param[in] mon  Monitor handle.
 * @return The monitor's DPI; the current g_dpi if it cannot be determined.
 */
static UINT GetMonitorDpi(HMONITOR mon)
{
    UINT result = g_dpi;
    HMODULE shcore = LoadLibraryW(L"shcore.dll");
    if (shcore) {
        typedef HRESULT (WINAPI *GetDpiForMonitorFn)(HMONITOR, int, UINT*, UINT*);
        GetDpiForMonitorFn fn = (GetDpiForMonitorFn)GetProcAddress(shcore, "GetDpiForMonitor");
        UINT dx = 0, dy = 0;
        if (fn && mon && SUCCEEDED(fn(mon, 0 /* MDT_EFFECTIVE_DPI */, &dx, &dy)) && dx)
            result = dx;
        FreeLibrary(shcore);
    }
    return result;
}

/**
 * @brief  Compute the window rectangle needed for a given client size at a DPI.
 *
 * Uses AdjustWindowRectExForDpi() when available (Windows 10 1607+), so the
 * caption and borders are the right size for that DPI.
 *
 * @param[in,out] r      On entry the client rectangle; on return the window rectangle.
 * @param[in]     style  Window style.
 * @param[in]     menu   true if the window has a menu bar.
 * @param[in]     dpi    DPI to compute for.
 * Output: none (void).
 */
static void AdjustRectForDpi(RECT* r, DWORD style, BOOL menu, UINT dpi)
{
    typedef BOOL (WINAPI *AdjustFn)(LPRECT, DWORD, BOOL, DWORD, UINT);
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    AdjustFn fn = user32 ? (AdjustFn)GetProcAddress(user32, "AdjustWindowRectExForDpi") : NULL;
    if (fn) fn(r, style, menu, 0, dpi);
    else    AdjustWindowRectEx(r, style, menu, 0);
}

/**
 * @brief  Create the user-interface font for a DPI.
 *
 * The typeface is the standard Windows UI font; the size is 8 pt, enlarged by
 * UI_ZOOM_PCT and scaled to the DPI, so text stays proportional to the rest of the (scaled) layout.
 *
 * @param[in] dpi  Target DPI.
 * @return A new HFONT; the caller must release it with DeleteObject().
 */
static HFONT CreateGuiFont(UINT dpi)
{
    LOGFONTW lf = {};
    GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(lf), &lf);   // typeface of the UI font
    lf.lfHeight = -MulDiv(MulDiv(8, UI_ZOOM_PCT, 100), (int)dpi, 72);   // 8 pt, enlarged by UI_ZOOM_PCT
    lf.lfWidth  = 0;
    return CreateFontIndirectW(&lf);
}

/**
 * @brief  (Re)create the user-interface font for the current DPI and apply it
 *         to every control in the panel.
 * Output: none (void).
 */
static void RebuildGuiFont()
{
    HFONT nf = CreateGuiFont(g_dpi);
    if (!nf) return;
    for (auto& c : g_ctls) SendMessageW(c.h, WM_SETFONT, (WPARAM)nf, TRUE);
    HFONT old = g_guiFont;
    g_guiFont = nf;
    if (old) DeleteObject(old);
}

/**
 * @brief  Limit a value to an inclusive range.
 *
 * @tparam T   Any type supporting operator< and operator>.
 * @param[in] v    Value to limit.
 * @param[in] lo   Lowest permitted value.
 * @param[in] hi   Highest permitted value.
 * @return @p v if it lies within [@p lo, @p hi]; otherwise the nearest bound.
 */
template <class T> static T Clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }

/**
 * @brief  Remove leading and trailing white space from a string, in place.
 *
 * @param[in,out] s  NUL-terminated string to trim.
 * Output: none (void).
 */
static void TrimInPlace(wchar_t* s)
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
static void SetDefaults()
{
    wcscpy(g.fontName, L"Arial");
    g.fontSize    = 160;
    g.autoFit     = false;
    g.showSeconds = true;
    g.use24h      = false;
    g.textColor   = RGB(255, 255, 255);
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
static bool LoadSettings()
{
    if (GetFileAttributesW(g_iniPath.c_str()) == INVALID_FILE_ATTRIBUTES) return false;

    // [Clock]
    std::wstring f = GetIniStr(L"Clock", L"FontName", g.fontName);
    if (!f.empty()) { wcsncpy(g.fontName, f.c_str(), LF_FACESIZE - 1); g.fontName[LF_FACESIZE - 1] = 0; }
    g.fontSize    = Clamp(GetIniInt(L"Clock", L"FontSize", g.fontSize), MIN_FONT, MAX_FONT);
    g.autoFit     = GetIniBool(L"Clock", L"AutoFit", g.autoFit);
    g.showSeconds = GetIniBool(L"Clock", L"ShowSeconds", g.showSeconds);
    g.use24h      = GetIniBool(L"Clock", L"Use24Hour", g.use24h);
    g.textColor   = GetIniColor(L"Clock", L"TextColor", g.textColor);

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
static bool SaveSettings()
{
    WINDOWPLACEMENT wp = {}; wp.length = sizeof(wp);
    if (g_hwnd && GetWindowPlacement(g_hwnd, &wp)) {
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
    ok &= PutIniBool(L"Clock", L"AutoFit",     g.autoFit);
    ok &= PutIniBool(L"Clock", L"ShowSeconds", g.showSeconds);
    ok &= PutIniBool(L"Clock", L"Use24Hour",   g.use24h);
    ok &= PutIniColor(L"Clock", L"TextColor",  g.textColor);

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
    return ok;
}

// ------------------------------------------------------------ small helpers
/**
 * @brief  Parse and validate a dotted-quad IPv4 address string.
 *
 * @param[in]  s    Text such as L"192.168.1.10".
 * @param[out] out  Receives the four octets, most significant first.
 * @return true if @p s is a valid address (each octet 0-255, no trailing text,
 *         and not 0.0.0.0); false otherwise (@p out is then unchanged).
 */
static bool ParseIPv4(const wchar_t* s, BYTE out[4])
{
    int a, b, c, d; wchar_t extra;
    if (swscanf(s, L"%d.%d.%d.%d%c", &a, &b, &c, &d, &extra) != 4) return false;
    if (a < 0 || a > 255 || b < 0 || b > 255 || c < 0 || c > 255 || d < 0 || d > 255) return false;
    if (a == 0 && b == 0 && c == 0 && d == 0) return false;
    out[0] = (BYTE)a; out[1] = (BYTE)b; out[2] = (BYTE)c; out[3] = (BYTE)d;
    return true;
}

/** What kind of text the address box contains. */
enum AddressKind {
    ADDR_INVALID,     ///< Neither an IPv4 address nor a valid host name.
    ADDR_IPV4,        ///< A dotted-quad IPv4 address such as 192.168.1.10.
    ADDR_HOSTNAME     ///< A DNS host name such as "example.com" or "server01".
};

/**
 * @brief  Check whether text is a syntactically valid DNS host name.
 *
 * Accepts one or more dot-separated labels of 1-63 letters, digits, hyphens or
 * underscores (a label may not start or end with a hyphen), up to 253
 * characters, with an optional trailing dot.  ASCII only.  A name whose last
 * label is all digits (such as "999.1.1.1" or "123") is rejected, because it
 * would be a malformed IPv4 address, not a name.
 *
 * @param[in] s  Text to check (already trimmed).
 * @return true if @p s looks like a valid host name.
 */
static bool IsValidHostName(const wchar_t* s)
{
    size_t len = wcslen(s);
    if (len > 0 && s[len - 1] == L'.') --len;          // allow one trailing dot
    if (len == 0 || len > 253) return false;

    size_t labelStart = 0;
    bool lastAllDigits = true;
    for (size_t i = 0; i <= len; ++i) {
        if (i == len || s[i] == L'.') {
            size_t n = i - labelStart;
            if (n == 0 || n > 63) return false;                       // empty or too long label
            if (s[labelStart] == L'-' || s[i - 1] == L'-') return false;
            lastAllDigits = true;
            for (size_t k = labelStart; k < i; ++k)
                if (s[k] < L'0' || s[k] > L'9') { lastAllDigits = false; break; }
            labelStart = i + 1;
        } else {
            wchar_t c = s[i];
            bool ok = (c >= L'a' && c <= L'z') || (c >= L'A' && c <= L'Z') ||
                      (c >= L'0' && c <= L'9') || c == L'-' || c == L'_';
            if (!ok) return false;
        }
    }
    return !lastAllDigits;
}

/**
 * @brief  Decide whether the address text is an IPv4 address, a host name or
 *         neither.
 *
 * @param[in]  s    Address text (already trimmed).
 * @param[out] ip   Receives the four octets when the result is ADDR_IPV4
 *                  (may be NULL).
 * @return ADDR_IPV4, ADDR_HOSTNAME or ADDR_INVALID.
 */
static AddressKind ClassifyAddress(const wchar_t* s, BYTE* ip)
{
    BYTE b[4];
    if (ParseIPv4(s, b)) {
        if (ip) memcpy(ip, b, 4);
        return ADDR_IPV4;
    }
    return IsValidHostName(s) ? ADDR_HOSTNAME : ADDR_INVALID;
}

/**
 * @brief  Format an IPv4 address as dotted-quad text.
 *
 * @param[in] addr  Address in network byte order (first octet in the low byte).
 * @return Text such as L"93.184.216.34".
 */
static std::wstring AddrToText(DWORD addr)
{
    wchar_t b[20];
    _snwprintf(b, 20, L"%u.%u.%u.%u", (unsigned)(addr & 0xFF), (unsigned)((addr >> 8) & 0xFF),
               (unsigned)((addr >> 16) & 0xFF), (unsigned)((addr >> 24) & 0xFF));
    b[19] = 0;
    return b;
}

/**
 * @brief  Format the current local time according to the clock settings.
 *
 * Honors g.use24h and g.showSeconds, e.g. "14:05:09", "2:05 PM".
 *
 * @param[out] buf  Destination buffer, always NUL-terminated.
 * @param[in]  n    Size of @p buf in wide characters.
 * Output: none (void).
 */
static void FormatTime(wchar_t* buf, size_t n)
{
    SYSTEMTIME st; GetLocalTime(&st);
    if (g.use24h) {
        if (g.showSeconds) _snwprintf(buf, n, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
        else               _snwprintf(buf, n, L"%02d:%02d", st.wHour, st.wMinute);
    } else {
        int h = st.wHour % 12; if (h == 0) h = 12;
        const wchar_t* ap = st.wHour < 12 ? L"AM" : L"PM";
        if (g.showSeconds) _snwprintf(buf, n, L"%d:%02d:%02d %ls", h, st.wMinute, st.wSecond, ap);
        else               _snwprintf(buf, n, L"%d:%02d %ls", h, st.wMinute, ap);
    }
    buf[n - 1] = 0;
}

/**
 * @brief  Format a number of seconds as M:SS, or H:MM:SS when an hour or more.
 *
 * @param[in] secs  Seconds remaining.
 * @return The formatted text.
 */
static std::wstring FormatCountdown(ULONGLONG secs)
{
    wchar_t b[32];
    if (secs >= 3600) _snwprintf(b, 32, L"%llu:%02llu:%02llu", secs / 3600, (secs / 60) % 60, secs % 60);
    else              _snwprintf(b, 32, L"%llu:%02llu", secs / 60, secs % 60);
    b[31] = 0;
    return b;
}

/**
 * @brief  Build the text for the next-ping countdown.
 *
 * @param[in] now  Current tick count in milliseconds (GetTickCount64()).
 * @return "Ping disabled", "Pinging..." or "Next ping in M:SS" depending on
 *         the ping state.
 */
static std::wstring CountdownText(ULONGLONG now)
{
    if (!g.pingEnabled) return L"Ping disabled";
    if (g_pingBusy)     return L"Pinging...";
    LONGLONG ms = (LONGLONG)g_nextPing - (LONGLONG)now;
    ULONGLONG secs = ms <= 0 ? 0 : (ULONGLONG)((ms + 999) / 1000);
    return L"Next ping in " + FormatCountdown(secs);
}

/**
 * @brief  Describe the result of the most recent ping.
 *
 * @return "ON-LINE (n ms)", "OFF-LINE", "OFF-LINE (host not found)",
 *         "INVALID HOST" or "checking...".
 */
static std::wstring StatusWord()
{
    switch (g_state) {
    case PS_ONLINE: {
        wchar_t b[64];
        if (g_rtt == 0) return L"ON-LINE (<1 ms)";
        _snwprintf(b, 64, L"ON-LINE (%lu ms)", (unsigned long)g_rtt); b[63] = 0;
        return b;
    }
    case PS_OFFLINE: return g_unresolved ? L"OFF-LINE (host not found)" : L"OFF-LINE";
    case PS_INVALID: return L"INVALID HOST";
    default:         return L"checking...";
    }
}

/**
 * @brief  Build the text for the status label in the control panel.
 *
 * @return "Status: " followed by the ping result, or "Status: ping disabled".
 */
static std::wstring StatusLabelText()
{
    return g.pingEnabled ? L"Status: " + StatusWord() : std::wstring(L"Status: ping disabled");
}

/**
 * @brief  Set the text of a control only if it has changed (avoids flicker).
 *
 * @param[in] h   Handle of the control.
 * @param[in] s   New text.
 * Output: none (void).
 */
static void SetLabel(HWND h, const std::wstring& s)
{
    wchar_t cur[256]; GetWindowTextW(h, cur, 256);
    if (s != cur) SetWindowTextW(h, s.c_str());
}

/**
 * @brief  Select the window background color for the current state.
 *
 * When ping monitoring is enabled the online or offline color is used according
 * to the last ping result; otherwise (or while the result is unknown) the normal
 * background color is used.
 *
 * @return The background color to paint.
 */
static COLORREF CurrentBg()
{
    if (g.pingEnabled) {
        if (g_state == PS_ONLINE)  return g.onColor;
        if (g_state == PS_OFFLINE) return g.offColor;
    }
    return g.bgColor;
}

/**
 * @brief  Compute the area of the window used to display the clock.
 *
 * This is the client area minus the control panel (when it is visible).
 *
 * @param[in] hwnd  Main window handle.
 * @return The display rectangle in client coordinates.
 */
static RECT DisplayRect(HWND hwnd)
{
    RECT rc; GetClientRect(hwnd, &rc);
    if (g.showPanel) rc.bottom -= UiScale(PANEL_H);
    if (rc.bottom < rc.top) rc.bottom = rc.top;
    return rc;
}

/**
 * @brief  Request a repaint of the clock display area (not the control panel).
 *
 * @param[in] hwnd  Main window handle.
 * Output: none (void).
 */
static void InvalidateDisplay(HWND hwnd)
{
    RECT r = DisplayRect(hwnd);
    InvalidateRect(hwnd, &r, FALSE);
}

/**
 * @brief  Create a font of a given pixel height.
 *
 * @param[in] px    Character height in pixels.
 * @param[in] face  Typeface name.
 * @return A new HFONT; the caller must release it with DeleteObject().
 */
static HFONT MakeFont(int px, const wchar_t* face)
{
    return CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       VARIABLE_PITCH | FF_DONTCARE, face);
}

/**
 * @brief  Find the largest font size at which the text fits inside a rectangle.
 *
 * Uses a binary search between MIN_FONT and MAX_FONT (scaled to the current
 * DPI), leaving a small margin.  Everything is in physical pixels.
 *
 * @param[in] hdc   Device context used to measure text.
 * @param[in] r     Rectangle the text must fit within, in physical pixels.
 * @param[in] text  Text to measure.
 * @return The largest font height, in physical pixels, that fits.
 */
static int FitFontSize(HDC hdc, const RECT& r, const wchar_t* text)
{
    int aw = (int)((r.right - r.left) * 0.96) - Scale(8);
    int ah = (int)((r.bottom - r.top) * 0.94) - Scale(4);
    int lo = Scale(MIN_FONT), hi = Scale(MAX_FONT), best = lo;
    int len = (int)wcslen(text);
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        HFONT f = MakeFont(mid, g.fontName);
        HGDIOBJ o = SelectObject(hdc, f);
        SIZE sz = {};
        GetTextExtentPoint32W(hdc, text, len, &sz);
        SelectObject(hdc, o);
        DeleteObject(f);
        if (sz.cx <= aw && sz.cy <= ah) { best = mid; lo = mid + 1; }
        else hi = mid - 1;
    }
    return best;
}

// -------------------------------------------------------------------- ping
/** Work item handed to the ping thread (allocated by StartPing(), freed by the thread). */
struct PingJob {
    HWND    hwnd;                 ///< Window that receives the WM_PING_DONE message.
    wchar_t host[ADDR_CHARS];     ///< IPv4 address or host name to ping.
    DWORD   gen;                  ///< Value of g_pingGen when the ping was started.
};

/** Outcome of one ping, posted to the window (allocated by the thread, freed by
 *  the window procedure). */
struct PingResult {
    DWORD gen;          ///< Value of g_pingGen when the ping was started.
    bool  ok;           ///< true if an echo reply was received.
    bool  unresolved;   ///< true if the host name could not be resolved to IPv4.
    DWORD rtt;          ///< Round-trip time in milliseconds (when ok).
    DWORD addr;         ///< IPv4 address pinged, network byte order (0 if unresolved).
};

/**
 * @brief  Resolve a host name or IPv4 address text to an IPv4 address.
 *
 * A dotted-quad is converted directly; anything else is looked up with the
 * system resolver (DNS, hosts file, etc.), which can take several seconds, so
 * this must be called from a worker thread.  Only IPv4 results are used.
 *
 * @param[in] host  IPv4 address or host name.
 * @return The address in network byte order, or 0 if it could not be resolved.
 */
static DWORD ResolveIPv4(const wchar_t* host)
{
    BYTE b[4];
    if (ParseIPv4(host, b))
        return (DWORD)b[0] | ((DWORD)b[1] << 8) | ((DWORD)b[2] << 16) | ((DWORD)b[3] << 24);

    ADDRINFOW hints = {};
    hints.ai_family   = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    ADDRINFOW* list = NULL;
    DWORD addr = 0;
    if (GetAddrInfoW(host, NULL, &hints, &list) == 0) {
        for (ADDRINFOW* p = list; p; p = p->ai_next) {
            if (p->ai_family == AF_INET && p->ai_addr) {
                addr = ((const sockaddr_in*)p->ai_addr)->sin_addr.S_un.S_addr;
                break;
            }
        }
    }
    if (list) FreeAddrInfoW(list);
    return addr;
}

/**
 * @brief  Worker thread that resolves the target and sends one ICMP echo request.
 *
 * Runs off the UI thread so a slow DNS lookup or an unreachable host never
 * freezes the window.  When finished it posts WM_PING_DONE to the window with
 * lParam pointing to a heap-allocated PingResult (the window procedure frees it).
 *
 * @param[in] p  Pointer to a heap-allocated PingJob; ownership passes to the
 *               thread, which deletes it.
 * @return Always 0.
 */
static DWORD WINAPI PingThread(LPVOID p)
{
    PingJob* j = (PingJob*)p;
    PingResult* res = new PingResult();
    res->gen = j->gen;

    res->addr = ResolveIPv4(j->host);
    if (res->addr == 0) {
        res->unresolved = true;
    } else {
        HANDLE h = IcmpCreateFile();
        if (h != INVALID_HANDLE_VALUE) {
            char data[32] = "PCDServerStatus ping";
            alignas(8) BYTE reply[sizeof(ICMP_ECHO_REPLY) + sizeof(data) + 8 + 64];
            DWORD n = IcmpSendEcho(h, res->addr, data, (WORD)sizeof(data), NULL,
                                   reply, (DWORD)sizeof(reply), PING_TIMEOUT);
            if (n > 0) {
                PICMP_ECHO_REPLY r = (PICMP_ECHO_REPLY)reply;
                if (r->Status == IP_SUCCESS) { res->ok = true; res->rtt = r->RoundTripTime; }
            }
            IcmpCloseHandle(h);
        }
    }

    if (!PostMessageW(j->hwnd, WM_PING_DONE, 0, (LPARAM)res))
        delete res;                        // window already gone
    delete j;
    return 0;
}

/**
 * @brief  Begin a ping of the configured address or host name.
 *
 * Checks that the text is an IPv4 address or a valid host name and launches
 * PingThread (which does the name lookup).  Invalid text sets the state to
 * PS_INVALID and schedules the next attempt.
 *
 * @param[in] hwnd  Window that receives the WM_PING_DONE message.
 * Output: none (void).
 */
static void StartPing(HWND hwnd)
{
    if (ClassifyAddress(g.address, NULL) == ADDR_INVALID) {
        g_state = PS_INVALID;
        g_unresolved = false;
        g_resolvedAddr = 0;
        g_nextPing = GetTickCount64() + (ULONGLONG)g.intervalSec * 1000ULL;
        InvalidateDisplay(hwnd);
        return;
    }
    PingJob* j = new PingJob;
    j->hwnd = hwnd;
    wcsncpy(j->host, g.address, ADDR_CHARS - 1);
    j->host[ADDR_CHARS - 1] = 0;
    j->gen  = g_pingGen;
    g_pingBusy = true;
    HANDLE th = CreateThread(NULL, 0, PingThread, j, 0, NULL);
    if (!th) {
        delete j;
        g_pingBusy = false;
        g_nextPing = GetTickCount64() + (ULONGLONG)g.intervalSec * 1000ULL;
        return;
    }
    CloseHandle(th);
}

/**
 * @brief  Reset the ping state and schedule the next ping.
 *
 * Increments the ping generation (so results of any in-flight ping are
 * ignored) and sets the state to unknown.
 *
 * @param[in] delayMs  Delay before the next ping, in milliseconds.
 * Output: none (void).
 */
static void RestartPingSchedule(ULONGLONG delayMs)
{
    g_pingGen++;
    g_state = PS_UNKNOWN;
    g_unresolved = false;
    g_resolvedAddr = 0;
    g_nextPing = GetTickCount64() + delayMs;
}

// ---------------------------------------------------------- control <-> data

/**
 * @brief  Callback for EnumFontFamiliesEx that fills the font combo box.
 *
 * Skips vertical ("@") faces and raster fonts, and avoids duplicate names.
 * The second (TEXTMETRICW) parameter is unused.
 *
 * @param[in] lf    Logical font data for the enumerated face.
 * @param[in] type  Font type flags.
 * @param[in] lp    Handle of the combo box to fill (passed as LPARAM).
 * @return 1 to continue enumeration.
 */
static int CALLBACK EnumFontProc(const LOGFONTW* lf, const TEXTMETRICW*, DWORD type, LPARAM lp)
{
    if (lf->lfFaceName[0] == L'@') return 1;
    if (type & RASTER_FONTTYPE) return 1;
    HWND combo = (HWND)lp;
    if (SendMessageW(combo, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)lf->lfFaceName) == CB_ERR)
        SendMessageW(combo, CB_ADDSTRING, 0, (LPARAM)lf->lfFaceName);
    return 1;
}

/**
 * @brief  Update the font-size spin control from g.fontSize without
 *         triggering a change notification.
 *
 * Used after auto-fit computes a new size.
 *
 * Output: none (void).
 */
static void SetSizeControl()
{
    g_updating = true;
    SendMessageW(g_hSizeUd, UDM_SETPOS32, 0, g.fontSize);
    g_updating = false;
}

/**
 * @brief  Show the configured address (g.address) in the host / IPv4 edit box.
 *
 * Does not trigger change handling.
 * Output: none (void).
 */
static void SetAddressControl()
{
    bool wasUpdating = g_updating;
    g_updating = true;
    SetWindowTextW(g_hAddr, g.address);
    g_updating = wasUpdating;
}

/**
 * @brief  Update every control in the panel to reflect the current settings.
 *
 * Called at start-up and after settings are loaded from the INI file.
 *
 * Output: none (void).
 */
static void SyncControlsFromSettings()
{
    g_updating = true;

    int i = (int)SendMessageW(g_hFont, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)g.fontName);
    if (i == CB_ERR) i = (int)SendMessageW(g_hFont, CB_ADDSTRING, 0, (LPARAM)g.fontName);
    SendMessageW(g_hFont, CB_SETCURSEL, i, 0);

    SendMessageW(g_hSizeUd, UDM_SETPOS32, 0, g.fontSize);
    SendMessageW(g_hAutoFit, BM_SETCHECK, g.autoFit ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(g_hSize, !g.autoFit);
    EnableWindow(g_hSizeUd, !g.autoFit);

    SendMessageW(g_hSeconds, BM_SETCHECK, g.showSeconds ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_hH12, BM_SETCHECK, g.use24h ? BST_UNCHECKED : BST_CHECKED, 0);
    SendMessageW(g_hH24, BM_SETCHECK, g.use24h ? BST_CHECKED : BST_UNCHECKED, 0);

    SetAddressControl();

    SendMessageW(g_hPingEn, BM_SETCHECK, g.pingEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(g_hPingNow, g.pingEnabled);
    SendMessageW(g_hIntUd, UDM_SETPOS32, 0, g.intervalSec);

    CheckMenuItem(g_hMenu, IDM_AUTOSAVE, MF_BYCOMMAND | (g.saveOnExit ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(g_hMenu, IDM_SHOWPANEL, MF_BYCOMMAND | (g.showPanel ? MF_CHECKED : MF_UNCHECKED));

    g_updating = false;

    InvalidateRect(g_hwnd, NULL, FALSE);
    for (auto& c : g_ctls) {
        int id = GetDlgCtrlID(c.h);
        if (id == CID_TEXTCOLOR || id == CID_BGCOLOR || id == CID_ONCOLOR || id == CID_OFFCOLOR)
            InvalidateRect(c.h, NULL, TRUE);
    }
}

/**
 * @brief  Copy the host name / IPv4 address from the edit box into the settings.
 *
 * Leading and trailing blanks are removed.  If the address has changed, the
 * ping schedule is restarted so the new address is checked shortly afterwards.
 * Does nothing while the controls are being updated programmatically.
 *
 * Output: none (void).
 */
static void SyncAddressFromControl()
{
    if (g_updating) return;
    wchar_t buf[ADDR_CHARS];
    GetWindowTextW(g_hAddr, buf, ADDR_CHARS);
    buf[ADDR_CHARS - 1] = 0;
    TrimInPlace(buf);
    if (wcscmp(buf, g.address) != 0) {
        wcscpy(g.address, buf);
        RestartPingSchedule(1500);    // ping the new address shortly after the edit settles
    }
}

/**
 * @brief  Compute the top-left corner of the control panel.
 *
 * The panel is centered horizontally and sits at the bottom of the client area.
 *
 * @param[in]  hwnd  Main window handle.
 * @param[out] x0    Receives the panel's left edge in client coordinates.
 * @param[out] y0    Receives the panel's top edge in client coordinates.
 * Output: none (void).
 */
static void PanelOrigin(HWND hwnd, int* x0, int* y0)
{
    RECT rc; GetClientRect(hwnd, &rc);
    *x0 = (rc.right - UiScale(PANEL_W)) / 2; if (*x0 < 0) *x0 = 0;
    *y0 = rc.bottom - UiScale(PANEL_H);
}

/**
 * @brief  Draw an etched group frame with a caption, like a group box.
 *
 * The frame's background is always the standard (static) button-face color;
 * it is never affected by the ping state colors, which apply only to the
 * clock display area.
 *
 * @param[in] hdc      Device context to draw into.
 * @param[in] x        Left edge of the frame (physical pixels).
 * @param[in] y        Top edge (the top of the caption text), physical pixels.
 * @param[in] w        Width in physical pixels.
 * @param[in] h        Height in physical pixels, including the caption.
 * @param[in] caption  Caption text drawn on the top edge of the frame.
 * Output: none (void).
 */
static void DrawGroupFrame(HDC hdc, int x, int y, int w, int h, const wchar_t* caption)
{
    HGDIOBJ of = SelectObject(hdc, g_guiFont);
    SIZE ts = {};
    GetTextExtentPoint32W(hdc, caption, (int)wcslen(caption), &ts);

    // Fill the whole group (interior included) with the fixed panel color so
    // its background never depends on anything else being painted.
    RECT whole = { x, y, x + w, y + h };
    FillRect(hdc, &whole, (HBRUSH)(COLOR_BTNFACE + 1));

    RECT frame = { x, y + ts.cy / 2, x + w, y + h };
    DrawEdge(hdc, &frame, EDGE_ETCHED, BF_RECT);

    RECT cap = { x + UiScale(8), y, x + UiScale(8) + ts.cx + UiScale(6), y + ts.cy };
    FillRect(hdc, &cap, (HBRUSH)(COLOR_BTNFACE + 1));      // gap in the frame line
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, GetSysColor(COLOR_BTNTEXT));
    DrawTextW(hdc, caption, -1, &cap, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
    SelectObject(hdc, of);
}

/**
 * @brief  Position the control panel at the bottom of the window, centered.
 *
 * Also shows or hides the panel according to g.showPanel, and re-attaches the
 * spin controls to their edit boxes (restoring the values shown in them).
 *
 * @param[in] hwnd  Main window handle.
 * Output: none (void).
 */
static void LayoutControls(HWND hwnd)
{
    int x0, y0;
    PanelOrigin(hwnd, &x0, &y0);
    UINT vis = g.showPanel ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;

    for (auto& c : g_ctls)
        if (c.mv)
            SetWindowPos(c.h, NULL, x0 + UiScale(c.x), y0 + UiScale(c.y), UiScale(c.w), UiScale(c.hh),
                         SWP_NOZORDER | SWP_NOACTIVATE | vis);

    // Re-attach the spin controls (this shrinks each edit box to make room for
    // its spinner) and push the current values back into the edit boxes, since
    // a spin control only writes to its buddy when its position is set.
    g_updating = true;
    SendMessageW(g_hSizeUd, UDM_SETBUDDY, (WPARAM)g_hSize, 0);
    SendMessageW(g_hIntUd, UDM_SETBUDDY, (WPARAM)g_hInterval, 0);
    SendMessageW(g_hSizeUd, UDM_SETPOS32, 0, g.fontSize);
    SendMessageW(g_hIntUd, UDM_SETPOS32, 0, g.intervalSec);
    g_updating = false;

    for (auto& c : g_ctls)
        if (!c.mv) ShowWindow(c.h, g.showPanel ? SW_SHOWNOACTIVATE : SW_HIDE);
}

/**
 * @brief  Create a child control and record its layout position.
 *
 * @param[in] parent  Parent window.
 * @param[in] cls     Window class name (e.g. L"BUTTON").
 * @param[in] txt     Initial control text.
 * @param[in] style   Window styles (WS_CHILD | WS_VISIBLE are added).
 * @param[in] x       Left edge relative to the control panel, in 96-DPI pixels.
 * @param[in] y       Top edge relative to the control panel, in 96-DPI pixels.
 * @param[in] w       Width in 96-DPI pixels.
 * @param[in] h       Height in 96-DPI pixels.
 *                    (All four are scaled to the current DPI when used.)
 * @param[in] id      Control identifier (CID_...).
 * @param[in] ex      Extended window styles (default 0).
 * @param[in] mv      true if LayoutControls() should position this control;
 *                    false for controls (spinners) that follow a buddy window.
 * @return Handle of the new control.
 */
static HWND AddCtl(HWND parent, const wchar_t* cls, const wchar_t* txt, DWORD style,
                   int x, int y, int w, int h, int id, DWORD ex = 0, bool mv = true)
{
    // Create the control at its final size.  Composite controls such as the
    // IP address control lay out their sub-fields when created, so creating
    // them tiny and resizing later leaves their text invisible.
    HWND c = CreateWindowExW(ex, cls, txt, WS_CHILD | WS_VISIBLE | style, 0, 0, UiScale(w), UiScale(h),
                             parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    SendMessageW(c, WM_SETFONT, (WPARAM)g_guiFont, TRUE);
    g_ctls.push_back({c, x, y, w, h, mv});
    return c;
}

/**
 * @brief  Create all controls in the control panel and fill the font list.
 *
 * @param[in] hwnd  Main window handle (parent of the controls).
 * Output: none (void).
 */
static void CreateControls(HWND hwnd)
{
    const DWORD TAB = WS_TABSTOP;
    const DWORD LBL = SS_LEFT | SS_NOPREFIX;

    // The "Clock" and "Ping" group frames are drawn by DrawGroupFrame() in
    // WM_PAINT rather than with BS_GROUPBOX controls, which leave their
    // interiors unpainted when the parent window clips its children.

    // --- Clock group
    AddCtl(hwnd, L"STATIC", L"Font:", LBL, 18, 26, 34, 16, 0);
    g_hFont = AddCtl(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_SORT | WS_VSCROLL | TAB,
                     54, 22, 180, 300, CID_FONT);
    AddCtl(hwnd, L"STATIC", L"Size:", LBL, 244, 26, 30, 16, 0);
    g_hSize = AddCtl(hwnd, L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL | TAB, 276, 22, 56, 22, CID_SIZE,
                     WS_EX_CLIENTEDGE);
    g_hSizeUd = AddCtl(hwnd, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
                       0, 0, 0, 0, CID_SIZE_UD, 0, false);
    AddCtl(hwnd, L"STATIC", L"px", LBL, 340, 26, 24, 16, 0);

    g_hAutoFit = AddCtl(hwnd, L"BUTTON", L"Auto-fit to window", BS_AUTOCHECKBOX | TAB, 18, 52, 140, 20, CID_AUTOFIT);
    AddCtl(hwnd, L"BUTTON", L"Text color",  BS_OWNERDRAW | TAB, 162, 50, 100, 24, CID_TEXTCOLOR);
    AddCtl(hwnd, L"BUTTON", L"Background",  BS_OWNERDRAW | TAB, 268, 50, 104, 24, CID_BGCOLOR);

    g_hSeconds = AddCtl(hwnd, L"BUTTON", L"Show seconds", BS_AUTOCHECKBOX | TAB, 18, 80, 100, 20, CID_SECONDS);
    g_hH12 = AddCtl(hwnd, L"BUTTON", L"12-hour", BS_AUTORADIOBUTTON | WS_GROUP | TAB, 124, 80, 70, 20, CID_H12);
    g_hH24 = AddCtl(hwnd, L"BUTTON", L"24-hour", BS_AUTORADIOBUTTON, 198, 80, 70, 20, CID_H24);

    // --- Ping group
    AddCtl(hwnd, L"STATIC", L"Host / IPv4:", LBL, 396, 26, 80, 16, 0);
    g_hAddr = AddCtl(hwnd, L"EDIT", L"", ES_AUTOHSCROLL | TAB, 478, 22, 144, 22, CID_ADDR, WS_EX_CLIENTEDGE);
    SendMessageW(g_hAddr, EM_LIMITTEXT, 253, 0);
    g_hPingEn = AddCtl(hwnd, L"BUTTON", L"Enable ping", BS_AUTOCHECKBOX | TAB, 630, 24, 110, 20, CID_PING_EN);

    AddCtl(hwnd, L"STATIC", L"Interval (sec):", LBL, 396, 54, 76, 16, 0);
    g_hInterval = AddCtl(hwnd, L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL | TAB, 474, 50, 60, 22, CID_INTERVAL,
                         WS_EX_CLIENTEDGE);
    g_hIntUd = AddCtl(hwnd, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
                      0, 0, 0, 0, CID_INT_UD, 0, false);
    g_hPingNow = AddCtl(hwnd, L"BUTTON", L"Ping now", BS_PUSHBUTTON | TAB, 548, 49, 84, 24, CID_PINGNOW);

    AddCtl(hwnd, L"BUTTON", L"Online bg",  BS_OWNERDRAW | TAB, 396, 78, 110, 24, CID_ONCOLOR);
    AddCtl(hwnd, L"BUTTON", L"Offline bg", BS_OWNERDRAW | TAB, 512, 78, 110, 24, CID_OFFCOLOR);

    // --- Bottom row
    AddCtl(hwnd, L"BUTTON", L"Save settings", BS_PUSHBUTTON | TAB, 8,   112, 120, 24, CID_SAVE);
    AddCtl(hwnd, L"BUTTON", L"Load settings", BS_PUSHBUTTON | TAB, 134, 112, 120, 24, CID_LOAD);
    g_hStatus = AddCtl(hwnd, L"STATIC", L"", LBL, 270, 117, 250, 18, CID_STATUS);
    g_hCount  = AddCtl(hwnd, L"STATIC", L"", LBL, 526, 117, 230, 18, CID_COUNTDOWN);

    // Attach each spin control to its edit box *before* any value is set, so the
    // value is written into the edit box.
    SendMessageW(g_hSizeUd, UDM_SETBUDDY, (WPARAM)g_hSize, 0);
    SendMessageW(g_hIntUd,  UDM_SETBUDDY, (WPARAM)g_hInterval, 0);
    SendMessageW(g_hSizeUd, UDM_SETRANGE32, MIN_FONT, MAX_FONT);
    SendMessageW(g_hIntUd,  UDM_SETRANGE32, MIN_INTERVAL, MAX_INTERVAL);

    // Populate the font list
    HDC dc = GetDC(NULL);
    LOGFONTW lf = {}; lf.lfCharSet = DEFAULT_CHARSET;
    EnumFontFamiliesExW(dc, &lf, (FONTENUMPROCW)EnumFontProc, (LPARAM)g_hFont, 0);
    ReleaseDC(NULL, dc);

    SyncControlsFromSettings();
    LayoutControls(hwnd);
}

/**
 * @brief  Switch the user interface to a new DPI.
 *
 * Rebuilds the control font for the new DPI.  The
 * caller is responsible for resizing the window and calling LayoutControls().
 * Does nothing if the DPI has not changed.
 *
 * @param[in] hwnd    Main window handle.
 * @param[in] newDpi  The new DPI.
 * Output: none (void).
 */
static void ApplyDpiChange(HWND hwnd, UINT newDpi)
{
    if (newDpi == 0 || newDpi == g_dpi) return;
    g_dpi = newDpi;
    RebuildGuiFont();
    g_lastSig.clear();
}

// ----------------------------------------------------------- window actions
/**
 * @brief  Move and size the window from the saved settings.
 *
 * The saved size is converted from the DPI it was saved at to the DPI of the
 * monitor the window will open on, so the window has the same apparent size
 * on any display.  If the saved position is no longer on any monitor the
 * window is centered on the primary work area instead.
 *
 * @param[in] hwnd  Main window handle.
 * @return true if saved placement was applied; false if none is saved, in
 *         which case the caller should show the window normally.
 */
static bool ApplyWindowPlacement(HWND hwnd)
{
    if (g.winW <= 0 || g.winH <= 0) return false;

    int savedDpi = g.winDpi > 0 ? g.winDpi : BASE_DPI;
    RECT r = { g.winX, g.winY, g.winX + g.winW, g.winY + g.winH };
    HMONITOR mon = MonitorFromRect(&r, MONITOR_DEFAULTTONULL);
    int dpi = mon ? (int)GetMonitorDpi(mon) : (int)g_dpi;
    int w = MulDiv(g.winW, dpi, savedDpi);
    int h = MulDiv(g.winH, dpi, savedDpi);

    if (mon) {
        r = { g.winX, g.winY, g.winX + w, g.winY + h };
    } else {                                               // saved position is off-screen
        RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0);
        int x = wa.left + ((wa.right - wa.left) - w) / 2;
        int y = wa.top  + ((wa.bottom - wa.top) - h) / 2;
        r = { x, y, x + w, y + h };
    }

    WINDOWPLACEMENT wp = {}; wp.length = sizeof(wp);
    wp.rcNormalPosition = r;
    wp.showCmd = g.maximized ? SW_SHOWMAXIMIZED : SW_SHOWNORMAL;
    g_applyingPlacement = true;            // keep WM_DPICHANGED from overriding the size
    SetWindowPlacement(hwnd, &wp);
    g_applyingPlacement = false;
    ApplyDpiChange(hwnd, GetWindowDpi(hwnd));   // in case Windows did not send WM_DPICHANGED
    return true;
}

/**
 * @brief  Show the Windows color chooser dialog.
 *
 * @param[in]     owner  Owner window of the dialog.
 * @param[in,out] c      On entry the initial color; on success the chosen color.
 * @return true if the user chose a color; false if cancelled.
 */
static bool PickColor(HWND owner, COLORREF& c)
{
    CHOOSECOLORW cc = {};
    cc.lStructSize  = sizeof(cc);
    cc.hwndOwner    = owner;
    cc.rgbResult    = c;
    cc.lpCustColors = g_custom;
    cc.Flags        = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) { c = cc.rgbResult; return true; }
    return false;
}

/**
 * @brief  Map a color-button control ID to the setting it edits.
 *
 * @param[in] id  Control ID (CID_TEXTCOLOR, CID_BGCOLOR, CID_ONCOLOR or
 *                CID_OFFCOLOR).
 * @return Pointer to the matching color in the global settings, or nullptr if
 *         @p id is not a color button.
 */
static COLORREF* ColorForId(int id)
{
    switch (id) {
    case CID_TEXTCOLOR: return &g.textColor;
    case CID_BGCOLOR:   return &g.bgColor;
    case CID_ONCOLOR:   return &g.onColor;
    case CID_OFFCOLOR:  return &g.offColor;
    }
    return nullptr;
}

/**
 * @brief  Save settings to the INI file and tell the user the outcome.
 *
 * @param[in] hwnd  Window used as the owner of the message box.
 * Output: none (void).
 */
static void ActionSave(HWND hwnd)
{
    if (SaveSettings())
        MessageBoxW(hwnd, (L"Settings saved to:\n" + g_iniPath).c_str(), APP_NAME, MB_OK | MB_ICONINFORMATION);
    else
        MessageBoxW(hwnd, (L"Could not write settings to:\n" + g_iniPath).c_str(), APP_NAME, MB_OK | MB_ICONERROR);
}

/**
 * @brief  Load settings from the INI file and apply them to the window.
 *
 * Warns the user if the file does not exist.  On success the window placement,
 * controls and ping schedule are refreshed.
 *
 * @param[in] hwnd  Main window handle.
 * Output: none (void).
 */
static void ActionLoad(HWND hwnd)
{
    if (!LoadSettings()) {
        MessageBoxW(hwnd, (L"Settings file not found:\n" + g_iniPath).c_str(), APP_NAME, MB_OK | MB_ICONWARNING);
        return;
    }
    ApplyWindowPlacement(hwnd);
    SyncControlsFromSettings();
    LayoutControls(hwnd);
    RestartPingSchedule(0);
    g_lastSig.clear();
    InvalidateRect(hwnd, NULL, FALSE);
}

/**
 * @brief  Periodic update (every TIMER_MS ms): start due pings, refresh the
 *         countdown/status labels, and repaint when the display text changes.
 *
 * @param[in] hwnd  Main window handle.
 * Output: none (void).
 */
static void OnTick(HWND hwnd)
{
    ULONGLONG now = GetTickCount64();
    if (g.pingEnabled && !g_pingBusy && now >= g_nextPing) StartPing(hwnd);

    wchar_t t[48]; FormatTime(t, 48);
    std::wstring cd = CountdownText(now);
    std::wstring st = StatusLabelText();
    SetLabel(g_hCount, cd);
    SetLabel(g_hStatus, st);

    std::wstring sig = std::wstring(t) + L"|" + cd + L"|" + st;
    if (sig != g_lastSig) { g_lastSig = sig; InvalidateDisplay(hwnd); }
}

// ------------------------------------------------------------------ painting
/**
 * @brief  Draw the clock display (background, ping status line and time).
 *
 * Rendering is double-buffered to avoid flicker.  When auto-fit is on, the
 * font size is recomputed for the available area.
 *
 * @param[in] hdc   Device context of the window.
 * @param[in] disp  Display rectangle (see DisplayRect()).
 * Output: none (void).
 */
static void PaintDisplay(HDC hdc, const RECT& disp)
{
    int w = disp.right - disp.left, h = disp.bottom - disp.top;
    if (w <= 0 || h <= 0) return;

    HDC mem = CreateCompatibleDC(hdc);
    HBITMAP bmp = CreateCompatibleBitmap(hdc, w, h);
    HGDIOBJ oldBmp = SelectObject(mem, bmp);

    RECT r = { 0, 0, w, h };
    HBRUSH br = CreateSolidBrush(CurrentBg());
    FillRect(mem, &r, br);
    DeleteObject(br);

    SetBkMode(mem, TRANSPARENT);
    SetTextColor(mem, g.textColor);

    RECT tr = r;
    int statusH = Scale(STATUS_H);
    if (g.pingEnabled && h > statusH * 2) {
        tr.bottom -= statusH;
        RECT sr = { 0, h - statusH, w, h };
        HFONT sf = MakeFont(Scale(16), L"Segoe UI");
        HGDIOBJ so = SelectObject(mem, sf);
        std::wstring target = g.address;
        if (g_resolvedAddr != 0 && ClassifyAddress(g.address, NULL) == ADDR_HOSTNAME)
            target += L" [" + AddrToText(g_resolvedAddr) + L"]";
        std::wstring line = L"Ping " + target + L": " + StatusWord() +
                            L"   |   " + CountdownText(GetTickCount64());
        DrawTextW(mem, line.c_str(), -1, &sr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_END_ELLIPSIS);
        SelectObject(mem, so);
        DeleteObject(sf);
    }

    wchar_t text[48]; FormatTime(text, 48);
    // g.fontSize is kept in 96-DPI pixels; the font actually drawn is in
    // physical pixels.  Auto-fit works in physical pixels and records the
    // result back in 96-DPI units.
    int size = Scale(g.fontSize);
    if (g.autoFit) {
        size = FitFontSize(mem, tr, text);
        int logical = Clamp(MulDiv(size, BASE_DPI, (int)g_dpi), MIN_FONT, MAX_FONT);
        if (logical != g.fontSize) { g.fontSize = logical; g_fitChanged = true; }
    }
    HFONT f = MakeFont(size, g.fontName);
    HGDIOBJ of = SelectObject(mem, f);
    DrawTextW(mem, text, -1, &tr, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
    SelectObject(mem, of);
    DeleteObject(f);

    // Copy to the window, hard-clipped to the display area so the clock
    // background (which changes with the ping result) can never reach the
    // control panel below it.
    int saved = SaveDC(hdc);
    IntersectClipRect(hdc, disp.left, disp.top, disp.right, disp.bottom);
    BitBlt(hdc, disp.left, disp.top, w, h, mem, 0, 0, SRCCOPY);
    RestoreDC(hdc, saved);
    SelectObject(mem, oldBmp);
    DeleteObject(bmp);
    DeleteDC(mem);
}

/**
 * @brief  Owner-draw a push button that shows a color swatch beside its label.
 *
 * @param[in] di     DRAWITEMSTRUCT supplied by WM_DRAWITEM.
 * @param[in] color  Color shown in the swatch.
 * Output: none (void).
 */
static void DrawColorButton(const DRAWITEMSTRUCT* di, COLORREF color)
{
    HDC dc = di->hDC;
    RECT r = di->rcItem;
    UINT st = DFCS_BUTTONPUSH;
    if (di->itemState & ODS_SELECTED) st |= DFCS_PUSHED;
    DrawFrameControl(dc, &r, DFC_BUTTON, st);

    int off = (di->itemState & ODS_SELECTED) ? Clamp(UiScale(1), 1, 3) : 0;
    RECT sw = { r.left + UiScale(7) + off, r.top + UiScale(5) + off,
                r.left + UiScale(27) + off, r.bottom - UiScale(5) + off };
    HBRUSH b = CreateSolidBrush(color);
    FillRect(dc, &sw, b);
    DeleteObject(b);
    FrameRect(dc, &sw, (HBRUSH)GetStockObject(BLACK_BRUSH));

    wchar_t txt[64]; GetWindowTextW(di->hwndItem, txt, 64);
    RECT tr = { sw.right + UiScale(6), r.top + off, r.right - UiScale(4), r.bottom + off };
    HGDIOBJ of = SelectObject(dc, g_guiFont);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
    DrawTextW(dc, txt, -1, &tr, DT_SINGLELINE | DT_VCENTER | DT_LEFT | DT_END_ELLIPSIS | DT_NOPREFIX);
    SelectObject(dc, of);

    if (di->itemState & ODS_FOCUS) {
        RECT fr = r; InflateRect(&fr, -UiScale(3), -UiScale(3));
        DrawFocusRect(dc, &fr);
    }
}

// -------------------------------------------------------------- window proc
/**
 * @brief  Main window procedure.
 *
 * Handles creation, resizing, painting, the update timer, the ping-complete
 * message, control notifications, menu commands and shutdown (optionally
 * saving settings on exit).
 *
 * @param[in] hwnd  Window handle.
 * @param[in] msg   Message identifier.
 * @param[in] wp    First message parameter.
 * @param[in] lp    Second message parameter.
 * @return Message-specific result; unhandled messages go to DefWindowProc().
 */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE:
        g_hwnd = hwnd;
        g_dpi = GetWindowDpi(hwnd);       // DPI of the monitor the window opened on
        RebuildGuiFont();                 // font for the controls about to be created
        CreateControls(hwnd);
        RestartPingSchedule(0);
        SetTimer(hwnd, TIMER_ID, TIMER_MS, NULL);
        return 0;

    case WM_GETMINMAXINFO: {
        MINMAXINFO* m = (MINMAXINFO*)lp;
        RECT r = { 0, 0, UiScale(g.showPanel ? PANEL_W : 300), Scale(g.showPanel ? 100 : 140) + (g.showPanel ? UiScale(PANEL_H) : 0) };
        AdjustRectForDpi(&r, (DWORD)GetWindowLongW(hwnd, GWL_STYLE), TRUE, g_dpi);
        m->ptMinTrackSize.x = r.right - r.left;
        m->ptMinTrackSize.y = r.bottom - r.top;
        return 0;
    }

    case WM_DPICHANGED: {
        // The window moved to a monitor with a different scale factor, or the
        // user changed the scaling.  Rebuild everything that depends on the
        // DPI, then adopt the size Windows suggests (the same apparent size).
        ApplyDpiChange(hwnd, HIWORD(wp));
        if (!g_applyingPlacement) {
            const RECT* sug = (const RECT*)lp;
            SetWindowPos(hwnd, NULL, sug->left, sug->top, sug->right - sug->left,
                         sug->bottom - sug->top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        LayoutControls(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_SIZE:
        if (wp != SIZE_MINIMIZED) {
            LayoutControls(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;

    case WM_ERASEBKGND: {
        // The clock area is painted (double-buffered) in WM_PAINT, so it is not
        // erased here, which avoids flicker.  Only the control panel area is
        // erased, always with the fixed button-face color, so the panel and its
        // group frames keep a static background whatever the ping state is.
        HDC dc = (HDC)wp;
        RECT clip, rc, area;
        GetClipBox(dc, &clip);
        GetClientRect(hwnd, &rc);
        if (g.showPanel) {
            RECT panel = { 0, DisplayRect(hwnd).bottom, rc.right, rc.bottom };
            if (IntersectRect(&area, &clip, &panel))
                FillRect(dc, &area, (HBRUSH)(COLOR_BTNFACE + 1));
        }
        return 1;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT rc; GetClientRect(hwnd, &rc);
        RECT disp = DisplayRect(hwnd);
        if (g.showPanel) {
            RECT p = { 0, disp.bottom, rc.right, rc.bottom };
            FillRect(hdc, &p, (HBRUSH)(COLOR_BTNFACE + 1));
            DrawEdge(hdc, &p, EDGE_ETCHED, BF_TOP);
            int px, py;
            PanelOrigin(hwnd, &px, &py);
            DrawGroupFrame(hdc, px + UiScale(8),   py + UiScale(2), UiScale(370), UiScale(104), L"Clock");
            DrawGroupFrame(hdc, px + UiScale(386), py + UiScale(2), UiScale(370), UiScale(104), L"Ping");
        }
        PaintDisplay(hdc, disp);
        EndPaint(hwnd, &ps);
        if (g_fitChanged) { g_fitChanged = false; SetSizeControl(); }
        return 0;
    }

    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLORBTN: {
        HDC dc = (HDC)wp;
        SetBkColor(dc, GetSysColor(COLOR_BTNFACE));
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));
        return (LRESULT)GetSysColorBrush(COLOR_BTNFACE);
    }

    case WM_DRAWITEM: {
        const DRAWITEMSTRUCT* di = (const DRAWITEMSTRUCT*)lp;
        if (di->CtlType == ODT_BUTTON) {
            COLORREF* c = ColorForId((int)di->CtlID);
            if (c) { DrawColorButton(di, *c); return TRUE; }
        }
        break;
    }

    case WM_TIMER:
        if (wp == TIMER_ID) OnTick(hwnd);
        return 0;

    case WM_PING_DONE: {
        g_pingBusy = false;
        PingResult* r = (PingResult*)lp;
        if (!r) return 0;
        PingResult res = *r;
        delete r;
        if (!g.pingEnabled) return 0;
        if (res.gen != g_pingGen) return 0;      // stale result for an old address
        g_state = res.ok ? PS_ONLINE : PS_OFFLINE;
        g_unresolved = res.unresolved;
        g_resolvedAddr = res.addr;
        g_rtt = res.rtt;
        g_nextPing = GetTickCount64() + (ULONGLONG)g.intervalSec * 1000ULL;
        g_lastSig.clear();
        OnTick(hwnd);
        InvalidateDisplay(hwnd);
        return 0;
    }

    case WM_COMMAND: {
        int id = LOWORD(wp), code = HIWORD(wp);
        switch (id) {
        case CID_FONT:
            if (code == CBN_SELCHANGE) {
                int i = (int)SendMessageW(g_hFont, CB_GETCURSEL, 0, 0);
                if (i != CB_ERR && SendMessageW(g_hFont, CB_GETLBTEXTLEN, i, 0) < LF_FACESIZE) {
                    SendMessageW(g_hFont, CB_GETLBTEXT, i, (LPARAM)g.fontName);
                    InvalidateDisplay(hwnd);
                }
            }
            break;
        case CID_SIZE:
            if (code == EN_CHANGE && !g_updating) {
                BOOL ok = FALSE;
                UINT v = GetDlgItemInt(hwnd, CID_SIZE, &ok, FALSE);
                if (ok && v >= (UINT)MIN_FONT && v <= (UINT)MAX_FONT) {
                    g.fontSize = (int)v;
                    InvalidateDisplay(hwnd);
                }
            }
            break;
        case CID_AUTOFIT:
            g.autoFit = SendMessageW(g_hAutoFit, BM_GETCHECK, 0, 0) == BST_CHECKED;
            EnableWindow(g_hSize, !g.autoFit);
            EnableWindow(g_hSizeUd, !g.autoFit);
            InvalidateDisplay(hwnd);
            break;
        case CID_SECONDS:
            g.showSeconds = SendMessageW(g_hSeconds, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_lastSig.clear(); InvalidateDisplay(hwnd);
            break;
        case CID_H12: case CID_H24:
            g.use24h = SendMessageW(g_hH24, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_lastSig.clear(); InvalidateDisplay(hwnd);
            break;
        case CID_TEXTCOLOR: case CID_BGCOLOR: case CID_ONCOLOR: case CID_OFFCOLOR:
            if (code == BN_CLICKED) {
                COLORREF* c = ColorForId(id);
                if (c && PickColor(hwnd, *c)) {
                    InvalidateRect((HWND)lp, NULL, TRUE);
                    InvalidateDisplay(hwnd);
                }
            }
            break;
        case CID_ADDR:
            if (code == EN_CHANGE) SyncAddressFromControl();
            break;
        case CID_INTERVAL:
            if (code == EN_CHANGE && !g_updating) {
                BOOL ok = FALSE;
                UINT v = GetDlgItemInt(hwnd, CID_INTERVAL, &ok, FALSE);
                if (ok && v >= (UINT)MIN_INTERVAL && v <= (UINT)MAX_INTERVAL) {
                    g.intervalSec = (int)v;
                    if (!g_pingBusy) g_nextPing = GetTickCount64() + (ULONGLONG)v * 1000ULL;
                }
            }
            break;
        case CID_PING_EN:
            g.pingEnabled = SendMessageW(g_hPingEn, BM_GETCHECK, 0, 0) == BST_CHECKED;
            EnableWindow(g_hPingNow, g.pingEnabled);
            RestartPingSchedule(0);
            g_lastSig.clear();
            OnTick(hwnd);
            InvalidateDisplay(hwnd);
            break;
        case CID_PINGNOW:
            if (g.pingEnabled && !g_pingBusy) { g_nextPing = 0; OnTick(hwnd); }
            break;
        case CID_SAVE: case IDM_SAVE: ActionSave(hwnd); break;
        case CID_LOAD: case IDM_LOAD: ActionLoad(hwnd); break;
        case IDM_AUTOSAVE:
            g.saveOnExit = !g.saveOnExit;
            CheckMenuItem(g_hMenu, IDM_AUTOSAVE, MF_BYCOMMAND | (g.saveOnExit ? MF_CHECKED : MF_UNCHECKED));
            break;
        case IDM_SHOWPANEL:
            g.showPanel = !g.showPanel;
            CheckMenuItem(g_hMenu, IDM_SHOWPANEL, MF_BYCOMMAND | (g.showPanel ? MF_CHECKED : MF_UNCHECKED));
            LayoutControls(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_EXIT:
            SendMessageW(hwnd, WM_CLOSE, 0, 0);
            break;
        }
        return 0;
    }

    case WM_CLOSE:
        if (g.saveOnExit) SaveSettings();
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        KillTimer(hwnd, TIMER_ID);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

// ---------------------------------------------------------------------- main
/**
 * @brief  Program entry point.
 *
 * Makes the process DPI aware (so the window is drawn crisply and at the same
 * apparent size on high-DPI displays), initializes common controls, determines
 * the INI path (next to the executable), loads settings, registers the window
 * class (with the embedded application icon), builds the menu, creates the
 * window and runs the message loop.  The second and third parameters (previous
 * instance and command line) are unused.
 *
 * @param[in] hInst      Handle of this application instance.
 * @param[in] nCmdShow   Initial show state requested by the system.
 * @return The exit code from the WM_QUIT message, or 1 if the window could not
 *         be created.
 */
int WINAPI WinMain(HINSTANCE hInst, HINSTANCE, LPSTR, int nCmdShow)
{
    g_hInst = hInst;

    EnableDpiAwareness();     // must come before any window is created

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_UPDOWN_CLASS | ICC_STANDARD_CLASSES };
    InitCommonControlsEx(&icc);

    WSADATA wsa;
    WSAStartup(MAKEWORD(2, 2), &wsa);     // needed by GetAddrInfoW (host name lookup)

    // INI lives next to the executable: PCDServerStatus.ini
    wchar_t path[MAX_PATH];
    GetModuleFileNameW(NULL, path, MAX_PATH);
    wchar_t* dot = wcsrchr(path, L'.');
    wchar_t* sl  = wcsrchr(path, L'\\');
    if (dot && (!sl || dot > sl)) *dot = 0;
    g_iniPath = std::wstring(path) + L".ini";

    SetDefaults();
    LoadSettings();

    WNDCLASSEXW wc = {};
    wc.cbSize        = sizeof(wc);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance     = hInst;
    wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = NULL;
    wc.lpszClassName = L"PCDServerStatusWnd";
    // Application icon from the embedded resource: the large size is used by
    // Alt+Tab and Explorer, the small size by the title bar and taskbar.
    wc.hIcon   = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON),
                                   LR_SHARED);
    wc.hIconSm = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                   LR_SHARED);
    if (!wc.hIcon)   wc.hIcon   = LoadIconW(NULL, IDI_APPLICATION);   // resource not linked in
    if (!wc.hIconSm) wc.hIconSm = wc.hIcon;
    RegisterClassExW(&wc);

    // Menu
    g_hMenu = CreateMenu();
    HMENU file = CreatePopupMenu();
    AppendMenuW(file, MF_STRING, IDM_SAVE, L"&Save Settings");
    AppendMenuW(file, MF_STRING, IDM_LOAD, L"&Load Settings");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING, IDM_AUTOSAVE, L"Save Settings on &Exit");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING, IDM_EXIT, L"E&xit");
    HMENU view = CreatePopupMenu();
    AppendMenuW(view, MF_STRING, IDM_SHOWPANEL, L"Show &Controls");
    AppendMenuW(g_hMenu, MF_POPUP, (UINT_PTR)file, L"&File");
    AppendMenuW(g_hMenu, MF_POPUP, (UINT_PTR)view, L"&View");

    HWND hwnd = CreateWindowExW(0, wc.lpszClassName, L"PCDServerStatus",
                                WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                                CW_USEDEFAULT, CW_USEDEFAULT, 1240, 700,
                                NULL, g_hMenu, hInst, NULL);
    if (!hwnd) return 1;

    if (!ApplyWindowPlacement(hwnd)) {
        // No saved placement: use the default size (1240 x 700 at 100%), scaled
        // so the window looks the same size whatever the display scaling is.
        if (g_dpi != BASE_DPI)
            SetWindowPos(hwnd, NULL, 0, 0, Scale(1240), Scale(700),
                         SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
        ShowWindow(hwnd, nCmdShow);
    }
    UpdateWindow(hwnd);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        TranslateMessage(&m);
        DispatchMessageW(&m);
    }
    WSACleanup();
    return (int)m.wParam;
}

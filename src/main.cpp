/**
 * @file    main.cpp
 * @brief   PCDServerStatus: program entry point, main window procedure and application logic.
 * @ingroup mod_app
 *
 * @details
 * PCDServerStatus shows the current time in GMT (UTC) and a Mission Elapsed Time
 * (MET) counted from a configurable launch date/time, each in a very large font
 * centered in the application window.  The user can choose the font, the size of
 * the GMT time, the size of the MET as a percentage of the GMT size (100% = the
 * same size), the text color and the window background color.  With auto-fit on,
 * both are enlarged or reduced together as the window is resized, keeping the
 * MET-to-GMT proportion.  The seconds can be shown or hidden on both, and the
 * GMT time can use a 12-hour or 24-hour format.
 *
 * The MET is displayed as T+DDD:HH:MM:SS counted from the launch date/time
 * (entered in GMT); before launch it counts down as T-DDD:HH:MM:SS.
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
 *   - [Clock]       font, size, MET scale, text color, seconds, 12/24-hour,
 *                   auto-fit, MET on/off and launch date/time
 *   - [Ping]        enable, address, interval, online/offline background colors
 *   - [Application] window position/size, background color, UI options
 *
 * @par Build (MinGW-w64, from an MSYS2 / MinGW shell)
 * Simply run @c make (see the Makefile; @c make @c help lists the other
 * targets, including @c make @c test).  The application icon (res/PCDServerStatus.ico)
 * is embedded through the resource script res/PCDServerStatus.rc, which is compiled
 * by the Makefile and linked in; without it the program still builds and runs,
 * showing the standard Windows application icon.
 *
 * @note Requires Windows 7 or later (Win32 API level 0x0601 is targeted).
 *
 * @par Source layout
 * The program is split into modules; each has a header documenting its interface.
 *  - @c main.cpp      entry point, window procedure, timer tick, save/load actions
 *  - @c common.h      shared Windows headers, constants, control and menu identifiers
 *  - @c dpi           DPI awareness and scaling helpers
 *  - @c settings      the Settings structure and the INI file
 *  - @c address       validation of IPv4 addresses and host names (pure)
 *  - @c timefmt       GMT, MET and countdown text (pure)
 *  - @c ping          the ICMP ping worker thread, schedule and status text
 *  - @c display       painting the GMT/MET display and auto-fit
 *  - @c panel         the control panel
 *  - @c help          the help screen
 *  - @c input         keyboard shortcuts and the mouse wheel
 *  - @c cmdline       command-line options (every setting, --config, --save)
 */

#include "common.h"
#include "dpi.h"
#include "settings.h"
#include "address.h"
#include "timefmt.h"
#include "ping.h"
#include "display.h"
#include "panel.h"
#include "help.h"
#include "input.h"
#include "cmdline.h"
#include "placement.h"
#include <shellapi.h>

HINSTANCE g_hInst;
HWND      g_hwnd;
HMENU     g_hMenu;

/** Signature of the last painted state (time|countdown|status); used to
 *  repaint only when something visible has changed. */
static std::wstring g_lastSig;

/** true while a saved window placement is being applied, so that a resulting
 *  WM_DPICHANGED does not override the size that was just computed. */
static bool g_applyingPlacement = false;

/** true while the window is in full-screen mode (declared in settings.h). */
bool g_fullscreen = false;

/** The window placement to return to when full-screen mode ends. */
static WINDOWPLACEMENT g_prevPlacement;

/** The window style to return to when full-screen mode ends. */
static LONG_PTR        g_prevStyle = 0;

/**
 * @brief  Get the window's restored placement for saving the settings.
 *
 * In full-screen mode the window itself covers the monitor, so the placement
 * remembered from before full-screen mode is returned instead.
 *
 * @param[out] wp  Receives the placement (its length field is set by this function).
 * @return true on success.
 */
bool GetRestoredPlacement(WINDOWPLACEMENT* wp)
{
    if (g_fullscreen) { *wp = g_prevPlacement; return true; }
    wp->length = sizeof(*wp);
    return GetWindowPlacement(g_hwnd, wp) != 0;
}

/**
 * @brief  Size the full-screen window to cover the whole monitor it is on.
 *
 * @param[in] hwnd  Main window handle.
 * Output: none (void).
 */
static void CoverMonitor(HWND hwnd)
{
    MONITORINFO mi = {}; mi.cbSize = sizeof(mi);
    if (!GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi)) return;
    SetWindowPos(hwnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top,
                 mi.rcMonitor.right - mi.rcMonitor.left, mi.rcMonitor.bottom - mi.rcMonitor.top,
                 SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
}

/**
 * @brief  Switch full-screen mode on or off.
 *
 * Full-screen mode removes the title bar, borders and menu and makes the window
 * cover the whole monitor it is on, hiding the control panel so the time display
 * fills the screen.  Leaving full-screen mode restores the style, menu and the
 * placement (including a maximized state) that the window had before.
 *
 * @param[in] hwnd  Main window handle.
 * @param[in] on    true to enter full-screen mode, false to leave it.
 * Output: none (void).
 */
static void SetFullScreen(HWND hwnd, bool on)
{
    if (on == g_fullscreen) return;
    g_applyingPlacement = true;               // keep WM_DPICHANGED from resizing the window
    if (on) {
        g_prevPlacement = {}; g_prevPlacement.length = sizeof(g_prevPlacement);
        GetWindowPlacement(hwnd, &g_prevPlacement);
        if (IsZoomed(hwnd)) ShowWindow(hwnd, SW_SHOWNORMAL);
        g_prevStyle = GetWindowLongPtrW(hwnd, GWL_STYLE);
        g_fullscreen = true;
        SetMenu(hwnd, NULL);
        SetWindowLongPtrW(hwnd, GWL_STYLE, g_prevStyle & ~(LONG_PTR)WS_OVERLAPPEDWINDOW);
        CoverMonitor(hwnd);
    } else {
        g_fullscreen = false;
        SetWindowLongPtrW(hwnd, GWL_STYLE, g_prevStyle);
        SetMenu(hwnd, g_hMenu);
        SetWindowPlacement(hwnd, &g_prevPlacement);
        SetWindowPos(hwnd, NULL, 0, 0, 0, 0,
                     SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
    }
    g_applyingPlacement = false;
    SetFocus(hwnd);                            // a control in the hidden panel must not keep the focus
    LayoutControls(hwnd);
    g_lastSig.clear();
    InvalidateRect(hwnd, NULL, FALSE);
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

/**
 * @brief  EnumDisplayMonitors callback: collect each monitor's work area.
 *
 * The device context and clipping rectangle arguments are not used.
 *
 * @param[in] mon     Monitor handle.
 * @param[in] param   Pointer to the std::vector<RECT> being filled.
 * @return TRUE to continue the enumeration.
 */
static BOOL CALLBACK CollectWorkArea(HMONITOR mon, HDC, LPRECT, LPARAM param)
{
    MONITORINFO mi = {}; mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) ((std::vector<RECT>*)param)->push_back(mi.rcWork);
    return TRUE;
}

/**
 * @brief  Move and size the window from the saved settings.
 *
 * The saved size is converted from the DPI it was saved at to the DPI of the
 * monitor the window will open on, so the window has the same apparent size
 * on any display.  If the check is enabled (Settings::centerOffscreen) and the
 * saved position is off-screen (its title bar cannot be reached on any monitor),
 * the window is centered in the work area of the monitor nearest to where it was;
 * with the check disabled the saved position is used as it is.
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
    HMONITOR mon = MonitorFromRect(&r, MONITOR_DEFAULTTONEAREST);
    int dpi = mon ? (int)GetMonitorDpi(mon) : (int)g_dpi;
    int w = MulDiv(g.winW, dpi, savedDpi);
    int h = MulDiv(g.winH, dpi, savedDpi);
    r = { g.winX, g.winY, g.winX + w, g.winY + h };

    if (g.centerOffscreen) {
        std::vector<RECT> areas;
        EnumDisplayMonitors(NULL, NULL, CollectWorkArea, (LPARAM)&areas);
        if (!areas.empty() &&
            !IsWindowReachable(r, areas.data(), (int)areas.size(), Scale(32), Scale(100))) {
            MONITORINFO mi = {}; mi.cbSize = sizeof(mi);       // nearest monitor to the saved position
            if (mon && GetMonitorInfoW(mon, &mi)) r = CenterInArea(w, h, mi.rcWork);
            else { RECT wa; SystemParametersInfoW(SPI_GETWORKAREA, 0, &wa, 0); r = CenterInArea(w, h, wa); }
        }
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
 *         countdown/status labels, and repaint when the GMT, MET or ping
 *         text changes.
 *
 * @param[in] hwnd  Main window handle.
 * Output: none (void).
 */
static void OnTick(HWND hwnd)
{
    ULONGLONG now = GetTickCount64();
    if (g.pingEnabled && !g_pingBusy && now >= g_nextPing) StartPing(hwnd);

    wchar_t t[48]; GmtText(t, 48);
    wchar_t m[48] = L""; if (g.showMet) MetText(m, 48);
    std::wstring cd = CountdownText(now);
    std::wstring st = StatusLabelText();
    SetLabel(g_hCount, cd);
    SetLabel(g_hStatus, st);

    std::wstring sig = std::wstring(t) + L"|" + m + L"|" + cd + L"|" + st;
    if (sig != g_lastSig) { g_lastSig = sig; InvalidateDisplay(hwnd); }
}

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

    case WM_LBUTTONDOWN: case WM_RBUTTONDOWN:
        // A click on the clock takes the keyboard focus away from any text box, so
        // the keyboard shortcuts work again (they are disabled while typing in a box).
        SetFocus(hwnd);
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO* m = (MINMAXINFO*)lp;
        if (g_fullscreen) {                       // let the window cover a monitor of any size
            MONITORINFO mi = {}; mi.cbSize = sizeof(mi);
            if (GetMonitorInfoW(MonitorFromWindow(hwnd, MONITOR_DEFAULTTONEAREST), &mi)) {
                m->ptMaxSize.x = m->ptMaxTrackSize.x = mi.rcMonitor.right - mi.rcMonitor.left;
                m->ptMaxSize.y = m->ptMaxTrackSize.y = mi.rcMonitor.bottom - mi.rcMonitor.top;
                m->ptMaxPosition.x = 0;
                m->ptMaxPosition.y = 0;
            }
            m->ptMinTrackSize.x = m->ptMinTrackSize.y = 0;
            return 0;
        }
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
        if (!g_applyingPlacement && !g_fullscreen) {
            const RECT* sug = (const RECT*)lp;
            SetWindowPos(hwnd, NULL, sug->left, sug->top, sug->right - sug->left,
                         sug->bottom - sug->top, SWP_NOZORDER | SWP_NOACTIVATE);
        }
        LayoutControls(hwnd);
        InvalidateRect(hwnd, NULL, FALSE);
        return 0;
    }

    case WM_DISPLAYCHANGE:
        if (g_fullscreen) CoverMonitor(hwnd);       // the monitor's size or position changed
        return 0;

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
        if (PanelShown()) {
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
        if (PanelShown()) {
            RECT p = { 0, disp.bottom, rc.right, rc.bottom };
            FillRect(hdc, &p, (HBRUSH)(COLOR_BTNFACE + 1));
            DrawEdge(hdc, &p, EDGE_ETCHED, BF_TOP);
            int px, py;
            PanelOrigin(hwnd, &px, &py);
            DrawGroupFrame(hdc, px + UiScale(8),   py + UiScale(2), UiScale(370), UiScale(132), L"Clock");
            DrawGroupFrame(hdc, px + UiScale(386), py + UiScale(2), UiScale(370), UiScale(132), L"Ping");
            DrawGroupFrame(hdc, px + UiScale(8),   py + UiScale(138), UiScale(748), UiScale(48), L"Mission Elapsed Time (MET)");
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

    case WM_NOTIFY: {
        const NMHDR* nh = (const NMHDR*)lp;
        if (nh->idFrom == CID_LAUNCH && nh->code == DTN_DATETIMECHANGE && !g_updating) {
            const NMDATETIMECHANGE* dc = (const NMDATETIMECHANGE*)lp;
            FILETIME ft;
            if (dc->dwFlags == GDT_VALID && SystemTimeToFileTime(&dc->st, &ft)) {
                g.launch = dc->st;
                g.launch.wMilliseconds = 0;
                g_lastSig.clear(); OnTick(hwnd);
                InvalidateDisplay(hwnd);
            }
        }
        return 0;
    }

    case WM_INITMENUPOPUP: {
        // Bring every check mark up to date just before a menu opens, whatever
        // changed the option (a control, a shortcut, a loaded settings file).
        auto chk = [](UINT id, bool on) { CheckMenuItem(g_hMenu, id, MF_BYCOMMAND | (on ? MF_CHECKED : MF_UNCHECKED)); };
        chk(IDM_SHOWPANEL, g.showPanel);   chk(IDM_VIEW_MET, g.showMet);
        chk(IDM_VIEW_SECONDS, g.showSeconds); chk(IDM_VIEW_24H, g.use24h);
        chk(IDM_VIEW_LOCAL, g.useLocal);   chk(IDM_VIEW_AUTOFIT, g.autoFit);
        chk(IDM_VIEW_FULLSCREEN, g_fullscreen);
        chk(IDM_AUTOSAVE, g.saveOnExit);  chk(IDM_CENTER, g.centerOffscreen);
        break;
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
        case CID_METSCALE:
            if (code == EN_CHANGE && !g_updating) {
                BOOL ok = FALSE;
                UINT v = GetDlgItemInt(hwnd, CID_METSCALE, &ok, FALSE);
                if (ok && v >= (UINT)MIN_MET_PCT && v <= (UINT)MAX_MET_PCT) {
                    g.metScale = (int)v;
                    InvalidateDisplay(hwnd);
                }
            }
            break;
        case CID_GMTADJ:
            if (code == EN_CHANGE && !g_updating) {
                BOOL ok = FALSE;
                int v = (int)GetDlgItemInt(hwnd, CID_GMTADJ, &ok, TRUE);   // signed
                if (ok && v >= MIN_GMT_ADJ && v <= MAX_GMT_ADJ) {
                    g.gmtAdjust = v;
                    g_lastSig.clear();
                    InvalidateDisplay(hwnd);
                }
            }
            break;
        case CID_AUTOFIT:
            g.autoFit = SendMessageW(g_hAutoFit, BM_GETCHECK, 0, 0) == BST_CHECKED;
            UpdateEnables();
            InvalidateDisplay(hwnd);
            break;
        case CID_METSHOW:
            g.showMet = SendMessageW(g_hShowMet, BM_GETCHECK, 0, 0) == BST_CHECKED;
            UpdateEnables();
            g_lastSig.clear(); OnTick(hwnd);
            InvalidateDisplay(hwnd);
            break;
        case CID_LOCAL:
            g.useLocal = SendMessageW(g_hLocal, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_lastSig.clear(); InvalidateDisplay(hwnd);
            break;
        case CID_STARTFS:
            g.startFullscreen = SendMessageW(g_hStartFs, BM_GETCHECK, 0, 0) == BST_CHECKED;
            break;
        case IDM_VIEW_FULLSCREEN: SetFullScreen(hwnd, !g_fullscreen); break;
        case IDM_VIEW_MET:     ToggleOption(hwnd, CID_METSHOW); break;
        case IDM_VIEW_SECONDS: ToggleOption(hwnd, CID_SECONDS); break;
        case IDM_VIEW_24H:     ToggleOption(hwnd, CID_H24);     break;
        case IDM_VIEW_LOCAL:   ToggleOption(hwnd, CID_LOCAL);   break;
        case IDM_VIEW_AUTOFIT: ToggleOption(hwnd, CID_AUTOFIT); break;
        case CID_SECONDS:
            g.showSeconds = SendMessageW(g_hSeconds, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_lastSig.clear(); InvalidateDisplay(hwnd);
            break;
        case CID_H12: case CID_H24:
            g.use24h = SendMessageW(g_hH24, BM_GETCHECK, 0, 0) == BST_CHECKED;
            g_lastSig.clear(); InvalidateDisplay(hwnd);
            break;
        case CID_TEXTCOLOR: case CID_SEPCOLOR: case CID_BGCOLOR: case CID_ONCOLOR: case CID_OFFCOLOR:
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
        case IDM_CENTER:
            g.centerOffscreen = !g.centerOffscreen;
            CheckMenuItem(g_hMenu, IDM_CENTER, MF_BYCOMMAND | (g.centerOffscreen ? MF_CHECKED : MF_UNCHECKED));
            break;
        case IDM_SHOWPANEL:
            g.showPanel = !g.showPanel;
            CheckMenuItem(g_hMenu, IDM_SHOWPANEL, MF_BYCOMMAND | (g.showPanel ? MF_CHECKED : MF_UNCHECKED));
            LayoutControls(hwnd);
            InvalidateRect(hwnd, NULL, FALSE);
            break;
        case IDM_HELP:
            ShowHelp(hwnd);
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

/**
 * @brief  Show a block of text to the user: on the console the program was started
 *         from (or its redirected output) if there is one, otherwise in a message box.
 *
 * The program is a GUI application, so it has no console of its own; this lets
 * `--help` and option errors appear in the terminal when it is started from one.
 *
 * @param[in] text   The text to show.
 * @param[in] error  true for an error report (message-box icon).
 * Output: none (void).
 */
static void ShowTextToUser(const std::wstring& text, bool error)
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode, wrote;
    if (!h || h == INVALID_HANDLE_VALUE) {                     // not redirected: try the parent's console
        if (AttachConsole(ATTACH_PARENT_PROCESS))
            h = CreateFileW(L"CONOUT$", GENERIC_WRITE, FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    }
    if (h && h != INVALID_HANDLE_VALUE) {
        std::wstring t = text; if (t.empty() || t.back() != L'\n') t += L"\n";
        if (GetConsoleMode(h, &mode)) {
            std::wstring crlf;
            for (wchar_t c : t) { if (c == L'\n') crlf += L'\r'; crlf += c; }
            if (WriteConsoleW(h, crlf.c_str(), (DWORD)crlf.size(), &wrote, NULL)) return;
        } else {                                               // redirected to a file or pipe: UTF-8
            int n = WideCharToMultiByte(CP_UTF8, 0, t.c_str(), -1, NULL, 0, NULL, NULL);
            std::string u(n > 0 ? n - 1 : 0, 0);
            if (n > 1) WideCharToMultiByte(CP_UTF8, 0, t.c_str(), -1, &u[0], n, NULL, NULL);
            if (WriteFile(h, u.data(), (DWORD)u.size(), &wrote, NULL)) return;
        }
    }
    MessageBoxW(NULL, text.c_str(), APP_NAME, MB_OK | (error ? MB_ICONERROR : MB_ICONINFORMATION));
}

/**
 * @brief  Apply the command line to the settings.
 *
 * The command line is parsed twice: first to find out which settings file to
 * use (--config) and whether to ignore it (--defaults), then again, after that
 * file has been loaded, to apply the individual options on top of it.
 *
 * @param[out] o         Receives the start-up options (--save, --save-only, ...).
 * @param[out] exitNow   Set to true when the program must end now instead of opening a window.
 * @return With @p exitNow false: 0.  With @p exitNow true: the exit code of the program
 *         (0 after --help or --save-only, 2 for bad options, 1 if the
 *         settings file could not be written).  Any message has been shown.
 */
static int ProcessCommandLine(CmdOptions& o, bool& exitNow)
{
    exitNow = false;
    int argc = 0;
    wchar_t** argvAll = CommandLineToArgvW(GetCommandLineW(), &argc);
    int n = argc > 0 ? argc - 1 : 0;                 // skip the program name
    wchar_t** args = argvAll ? argvAll + 1 : NULL;

    o = CmdOptions();
    o.help = o.useDefaults = o.hasConfig = o.save = o.saveOnly = false;

    // Pass 1: which settings file, and are there any errors?
    Settings scratch = g;
    std::wstring errors;
    ParseCommandLine(n, args, scratch, o, errors);
    if (!errors.empty()) {
        ShowTextToUser(L"Invalid command line:\n" + errors + L"\nUse --help to list the options.", true);
        LocalFree(argvAll);
        exitNow = true; return 2;
    }
    if (o.help) {
        ShowTextToUser(CommandLineUsage(), false);
        LocalFree(argvAll);
        exitNow = true; return 0;
    }

    // The settings file: the one named on the command line, or the default one.
    if (o.hasConfig) {
        wchar_t full[MAX_PATH];
        DWORD len = GetFullPathNameW(o.configFile.c_str(), MAX_PATH, full, NULL);
        g_iniPath = (len > 0 && len < MAX_PATH) ? full : o.configFile;
    }

    SetDefaults();
    if (!o.useDefaults) {
        bool found = LoadSettings();
        if (!found && o.hasConfig && !o.save && !o.saveOnly) {
            ShowTextToUser(L"Settings file not found:\n  " + g_iniPath, true);
            LocalFree(argvAll);
            exitNow = true; return 2;
        }
    }

    // Pass 2: the individual options override what the file said.
    CmdOptions again = CmdOptions();
    again.help = again.useDefaults = again.hasConfig = again.save = again.saveOnly = false;
    ParseCommandLine(n, args, g, again, errors);
    LocalFree(argvAll);

    if (o.save || o.saveOnly) {
        if (!SaveSettings()) {
            ShowTextToUser(L"Could not write settings to:\n  " + g_iniPath, true);
            exitNow = true; return 1;
        }
        if (o.saveOnly) { exitNow = true; return 0; }
    }
    return 0;
}

/**
 * @brief  Program entry point.
 *
 * Makes the process DPI aware (so the window is drawn crisply and at the same
 * apparent size on high-DPI displays), initializes common controls, determines
 * the INI path (next to the executable), loads settings and applies the
 * command-line options (see ProcessCommandLine()), registers the window
 * class (with the embedded application icon), builds the menu, creates the
 * window and runs the message loop (which also handles the keyboard
 * shortcuts, see HandleShortcut()).  The second and third parameters (previous
 * instance and the ANSI command line) are unused; the command line is read in
 * Unicode with GetCommandLineW().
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

    INITCOMMONCONTROLSEX icc = { sizeof(icc), ICC_UPDOWN_CLASS | ICC_DATE_CLASSES | ICC_STANDARD_CLASSES };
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

    // Settings: defaults, then the settings file, then the command-line options.
    CmdOptions cmd;
    bool exitNow = false;
    int rc = ProcessCommandLine(cmd, exitNow);
    if (exitNow) { WSACleanup(); return rc; }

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
    AppendMenuW(file, MF_STRING, IDM_SAVE, L"&Save Settings\tS");
    AppendMenuW(file, MF_STRING, IDM_LOAD, L"&Load Settings\tL");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING, IDM_AUTOSAVE, L"Save Settings on &Exit");
    AppendMenuW(file, MF_STRING, IDM_CENTER, L"Center Window if &Off-screen at Start-up");
    AppendMenuW(file, MF_SEPARATOR, 0, NULL);
    AppendMenuW(file, MF_STRING, IDM_EXIT, L"E&xit");
    HMENU view = CreatePopupMenu();
    AppendMenuW(view, MF_STRING, IDM_SHOWPANEL, L"Show &Controls\tO");
    AppendMenuW(view, MF_SEPARATOR, 0, NULL);
    AppendMenuW(view, MF_STRING, IDM_VIEW_MET,     L"Show &MET\tM");
    AppendMenuW(view, MF_STRING, IDM_VIEW_SECONDS, L"Show &Seconds\t:");
    AppendMenuW(view, MF_STRING, IDM_VIEW_24H,     L"24-&Hour Time");
    AppendMenuW(view, MF_STRING, IDM_VIEW_LOCAL,   L"&Local Time instead of GMT\tG");
    AppendMenuW(view, MF_STRING, IDM_VIEW_AUTOFIT, L"Auto-&fit to Window");
    AppendMenuW(view, MF_SEPARATOR, 0, NULL);
    AppendMenuW(view, MF_STRING, IDM_VIEW_FULLSCREEN, L"F&ull Screen\tF11");
    AppendMenuW(g_hMenu, MF_POPUP, (UINT_PTR)file, L"&File");
    HMENU help = CreatePopupMenu();
    AppendMenuW(help, MF_STRING, IDM_HELP, L"&Keyboard Shortcuts\tF1");
    AppendMenuW(g_hMenu, MF_POPUP, (UINT_PTR)view, L"&View");
    AppendMenuW(g_hMenu, MF_POPUP, (UINT_PTR)help, L"&Help");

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
    if (g.startFullscreen) SetFullScreen(hwnd, true);
    UpdateWindow(hwnd);

    MSG m;
    while (GetMessageW(&m, NULL, 0, 0) > 0) {
        // F1 opens the help screen from anywhere in the main window (even from a
        // text box, where it cannot be mistaken for typing).
        if (m.message == WM_KEYDOWN && m.wParam == VK_F1 && (m.hwnd == hwnd || IsChild(hwnd, m.hwnd))) {
            if (!(m.lParam & (1 << 30))) ShowHelp(hwnd);
            continue;
        }
        // F11 toggles full-screen mode from anywhere in the main window.
        if (m.message == WM_KEYDOWN && m.wParam == VK_F11 && (m.hwnd == hwnd || IsChild(hwnd, m.hwnd))) {
            if (!(m.lParam & (1 << 30))) SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDM_VIEW_FULLSCREEN, 0), 0);
            continue;
        }
        // Esc leaves full-screen mode (it does nothing in the normal window).
        if (g_fullscreen && m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE && (m.hwnd == hwnd || IsChild(hwnd, m.hwnd))) {
            if (!(m.lParam & (1 << 30))) SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDM_VIEW_FULLSCREEN, 0), 0);
            continue;
        }
        // The colon / semicolon key (toggle seconds) is recognized from its key-down.
        if (m.message == WM_KEYDOWN && (m.hwnd == hwnd || IsChild(hwnd, m.hwnd)) &&
            HandleShortcutKey(hwnd, m.wParam, m.lParam))
            continue;
        // Mouse wheel: scales the MET display.
        if (m.message == WM_MOUSEWHEEL && (m.hwnd == hwnd || IsChild(hwnd, m.hwnd)) &&
            HandleMouseWheel(hwnd, m.wParam))
            continue;
        TranslateMessage(&m);
        // Keyboard shortcuts: typed characters sent to the main window or any of
        // its controls (except text-entry controls) are handled here.
        if (m.message == WM_CHAR && (m.hwnd == hwnd || IsChild(hwnd, m.hwnd)) &&
            HandleShortcut(hwnd, (wchar_t)m.wParam, m.lParam))
            continue;
        DispatchMessageW(&m);
    }
    WSACleanup();
    return (int)m.wParam;
}

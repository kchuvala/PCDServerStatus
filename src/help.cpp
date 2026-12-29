/**
 * @file    help.cpp
 * @brief   The help screen listing the keyboard and mouse shortcuts.
 * @ingroup mod_help
 */
#include "help.h"
#include "dpi.h"
#include "panel.h"
#include "display.h"

/** One line of the help screen: a key (or keys) and what it does. */
struct HelpRow {
    const wchar_t* keys;   ///< The key or keys, e.g. L"O or o".
    const wchar_t* text;   ///< What the key does.
};

/** The keyboard and mouse shortcuts listed on the help screen. */
static const HelpRow HELP_ROWS[] = {
    { L"O  or  o",        L"Show or hide the settings panel" },
    { L"+",               L"Increase the MET size (5% steps, up to 300% of GMT)" },
    { L"-",               L"Decrease the MET size (5% steps, down to 10% of GMT)" },
    { L"S  or  s",        L"Save settings to the configuration file" },
    { L"L  or  l",        L"Load settings from the configuration file" },
    { L"P  or  p",        L"Ping now" },
    { L"M  or  m",        L"Show or hide the Mission Elapsed Time (MET)" },
    { L"G  or  g",        L"Switch the main clock between local time and GMT" },
    { L":  or  ;",        L"Show or hide seconds (GMT and MET)" },
    { L"Mouse wheel",     L"Scale the MET display up or down (hold Ctrl for 1% steps)" },
    { L"F11  (Esc exits)", L"Switch full-screen mode on or off; Esc leaves it" },
    { L"H, h, ?  or  F1", L"Show this help screen" },
};

/*
 * Help-window layout, in 96-DPI units before UiScale().  Everything below the
 * table is placed from the row count, so adding a shortcut moves the note, the
 * OK button and the window bottom down instead of overlapping them.
 */
static const int HELP_ROW_TOP   = 52;    ///< Top of the first table row.
static const int HELP_ROW_PITCH = 30;    ///< Distance between table rows.
static const int HELP_NOTE_GAP  = 10;    ///< Gap between the last row and the note.
static const int HELP_NOTE_H    = 58;    ///< Height reserved for the note (up to three lines).
static const int HELP_BTN_GAP   = 12;    ///< Gap between the note and the OK button.
static const int HELP_BTN_W     = 90;    ///< OK button width.
static const int HELP_BTN_H     = 28;    ///< OK button height.
static const int HELP_BOTTOM    = 16;    ///< Margin below the OK button.
static const int HELP_CLIENT_W  = 520;   ///< Client-area width.

/** Number of rows in HELP_ROWS. */
static const int HELP_ROW_COUNT = (int)(sizeof(HELP_ROWS) / sizeof(HELP_ROWS[0]));

/** @return Top of the note below the table (96-DPI units). */
static int HelpNoteTop() { return HELP_ROW_TOP + HELP_ROW_COUNT * HELP_ROW_PITCH + HELP_NOTE_GAP; }
/** @return Top of the OK button (96-DPI units). */
static int HelpButtonTop() { return HelpNoteTop() + HELP_NOTE_H + HELP_BTN_GAP; }
/** @return Client-area height of the help window (96-DPI units). */
static int HelpClientH() { return HelpButtonTop() + HELP_BTN_H + HELP_BOTTOM; }

/** Window class name of the help screen. */
static const wchar_t* HELP_CLASS = L"PCDServerStatusHelp";

/**
 * @brief  Window procedure of the help screen.
 *
 * Paints the title, the table of keyboard shortcuts and a note; the OK button
 * (or Escape, via the message loop in ShowHelp()) closes it.
 *
 * @param[in] hwnd  Help window handle.
 * @param[in] msg   Message identifier.
 * @param[in] wp    First message parameter.
 * @param[in] lp    Second message parameter.
 * @return Message-specific result; unhandled messages go to DefWindowProc().
 */
static LRESULT CALLBACK HelpProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        HWND ok = CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                  UiScale((HELP_CLIENT_W - HELP_BTN_W) / 2), UiScale(HelpButtonTop()), UiScale(HELP_BTN_W), UiScale(HELP_BTN_H), hwnd,
                                  (HMENU)(INT_PTR)IDOK, g_hInst, NULL);
        SendMessageW(ok, WM_SETFONT, (WPARAM)g_guiFont, TRUE);
        return 0;
    }

    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, GetSysColor(COLOR_BTNTEXT));

        // Title
        HFONT tf = MakeFont(UiScale(18), L"Segoe UI");
        HGDIOBJ of = SelectObject(dc, tf);
        RECT tr = { UiScale(20), UiScale(12), UiScale(500), UiScale(40) };
        DrawTextW(dc, L"Keyboard and Mouse Shortcuts", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SelectObject(dc, of);
        DeleteObject(tf);

        // Key font: the panel font in bold
        LOGFONTW lf = {};
        GetObjectW(g_guiFont, sizeof(lf), &lf);
        lf.lfWeight = FW_BOLD;
        HFONT bf = CreateFontIndirectW(&lf);

        for (int i = 0; i < HELP_ROW_COUNT; i++) {
            int y = UiScale(HELP_ROW_TOP + i * HELP_ROW_PITCH);
            RECT cap = { UiScale(20), y, UiScale(160), y + UiScale(26) };      // "key cap"
            FillRect(dc, &cap, (HBRUSH)GetStockObject(WHITE_BRUSH));
            DrawEdge(dc, &cap, EDGE_RAISED, BF_RECT);
            of = SelectObject(dc, bf);
            DrawTextW(dc, HELP_ROWS[i].keys, -1, &cap, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(dc, g_guiFont);
            RECT dr = { UiScale(174), y, UiScale(504), y + UiScale(26) };
            DrawTextW(dc, HELP_ROWS[i].text, -1, &dr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
            SelectObject(dc, of);
        }
        DeleteObject(bf);

        // Note
        of = SelectObject(dc, g_guiFont);
        RECT nr = { UiScale(20), UiScale(HelpNoteTop()), UiScale(500), UiScale(HelpNoteTop() + HELP_NOTE_H) };
        DrawTextW(dc, L"The shortcuts do not apply while you are typing in a text box, a drop-down list or the "
                      L"launch date/time field.  Press Esc, Enter or F1 (or click OK) to close this window.",
                  -1, &nr, DT_LEFT | DT_WORDBREAK | DT_NOPREFIX);
        SelectObject(dc, of);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_COMMAND:
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) SendMessageW(hwnd, WM_CLOSE, 0, 0);
        return 0;

    case WM_CLOSE: {
        HWND owner = GetWindow(hwnd, GW_OWNER);
        if (owner) EnableWindow(owner, TRUE);     // re-enable before destroying so the owner is reactivated
        DestroyWindow(hwnd);
        return 0;
    }
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/**
 * @brief  Show the help screen (a list of the keyboard shortcuts) and wait
 *         until it is closed.
 *
 * The help screen is a small window owned by the main window, which is disabled
 * while it is open.  It is closed with the OK button, Enter, Escape, F1, H or ?
 * (a nested message loop watches for these keys).  Sized for the current DPI.
 *
 * @param[in] owner  Main window handle.
 * Output: none (void).
 */
void ShowHelp(HWND owner)
{
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize        = sizeof(wc);
        wc.lpfnWndProc   = HelpProc;
        wc.hInstance     = g_hInst;
        wc.hCursor       = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = HELP_CLASS;
        wc.hIcon         = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                             GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), LR_SHARED);
        wc.hIconSm       = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                             GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
        RegisterClassExW(&wc);
        registered = true;
    }

    // Size the window so the client area fits the table, the note and the OK button (96-DPI, panel-zoomed units).
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT r = { 0, 0, UiScale(HELP_CLIENT_W), UiScale(HelpClientH()) };
    AdjustRectForDpi(&r, style, FALSE, g_dpi);
    int w = r.right - r.left, h = r.bottom - r.top;
    RECT or_; GetWindowRect(owner, &or_);
    int x = or_.left + ((or_.right - or_.left) - w) / 2;
    int y = or_.top + ((or_.bottom - or_.top) - h) / 3;
    HMONITOR mon = MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {}; mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {                      // keep it fully on the screen
        x = Clamp(x, (int)mi.rcWork.left, (int)std::max<LONG>(mi.rcWork.left, mi.rcWork.right - w));
        y = Clamp(y, (int)mi.rcWork.top,  (int)std::max<LONG>(mi.rcWork.top,  mi.rcWork.bottom - h));
    }

    HWND help = CreateWindowExW(WS_EX_DLGMODALFRAME, HELP_CLASS, L"PCDServerStatus Help", style,
                                x, y, w, h, owner, NULL, g_hInst, NULL);
    if (!help) return;
    EnableWindow(owner, FALSE);
    ShowWindow(help, SW_SHOW);
    UpdateWindow(help);
    SetForegroundWindow(help);
    SetFocus(GetDlgItem(help, IDOK));          // keys (Esc, Enter, H, ?, F1) go to the help screen

    MSG m;
    while (IsWindow(help) && GetMessageW(&m, NULL, 0, 0) > 0) {
        bool inHelp = (m.hwnd == help || IsChild(help, m.hwnd));
        if (inHelp && m.message == WM_KEYDOWN && (m.wParam == VK_ESCAPE || m.wParam == VK_F1)) {
            SendMessageW(help, WM_CLOSE, 0, 0);
            continue;
        }
        if (inHelp && m.message == WM_KEYDOWN && m.wParam == VK_RETURN) {
            SendMessageW(help, WM_CLOSE, 0, 0);
            continue;
        }
        if (inHelp && m.message == WM_CHAR && (m.wParam == L'h' || m.wParam == L'H' || m.wParam == L'?')) {
            SendMessageW(help, WM_CLOSE, 0, 0);
            continue;
        }
        if (!IsDialogMessageW(help, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(owner)) SetForegroundWindow(owner);
}

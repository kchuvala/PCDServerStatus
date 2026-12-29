/**
 * @file    panel.cpp
 * @brief   The control panel: creation, layout, painting of its group frames and color buttons, and synchronization with the settings.
 * @ingroup mod_panel
 */
#include "panel.h"
#include "settings.h"
#include "dpi.h"
#include "ping.h"
#include "display.h"

HFONT        g_guiFont;
bool      g_updating   = false;
HWND g_hFont;
HWND g_hSize;
HWND g_hSizeUd;
HWND g_hAddr;
HWND g_hInterval;
HWND g_hIntUd;
HWND g_hStatus;
HWND g_hCount;
HWND g_hPingNow;
HWND g_hAutoFit;
HWND g_hSeconds;
HWND g_hH12;
HWND g_hH24;
HWND g_hPingEn;
HWND g_hShowMet;
HWND g_hLocal;
HWND g_hStartFs;
HWND g_hLaunch;
HWND g_hMetScale;
HWND g_hMetScaleUd;
HWND g_hGmtAdj;
HWND g_hGmtAdjUd;

/** Custom colors remembered by the Windows color chooser dialog. */
static COLORREF     g_custom[16];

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

/**
 * @brief  (Re)create the user-interface font for the current DPI and apply it
 *         to every control in the panel.
 * Output: none (void).
 */
void RebuildGuiFont()
{
    HFONT nf = CreateGuiFont(g_dpi);
    if (!nf) return;
    for (auto& c : g_ctls) SendMessageW(c.h, WM_SETFONT, (WPARAM)nf, TRUE);
    HFONT old = g_guiFont;
    g_guiFont = nf;
    if (old) DeleteObject(old);
}

/**
 * @brief  Set the text of a control only if it has changed (avoids flicker).
 *
 * @param[in] h   Handle of the control.
 * @param[in] s   New text.
 * Output: none (void).
 */
void SetLabel(HWND h, const std::wstring& s)
{
    wchar_t cur[256]; GetWindowTextW(h, cur, 256);
    if (s != cur) SetWindowTextW(h, s.c_str());
}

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
void SetSizeControl()
{
    g_updating = true;
    SendMessageW(g_hSizeUd, UDM_SETPOS32, 0, g.fontSize);
    g_updating = false;
}

/**
 * @brief  Enable or disable the size and launch-time controls to match the
 *         auto-fit and "Show MET" settings.
 *
 * The size box is disabled while auto-fit chooses the size; the launch time
 * and MET size are disabled while the MET is hidden.
 *
 * Output: none (void).
 */
void UpdateEnables()
{
    EnableWindow(g_hSize, !g.autoFit);
    EnableWindow(g_hSizeUd, !g.autoFit);
    EnableWindow(g_hLaunch, g.showMet);
    EnableWindow(g_hMetScale, g.showMet);
    EnableWindow(g_hMetScaleUd, g.showMet);
}

/**
 * @brief  Show the launch date/time (g.launch) in the date/time picker.
 *
 * Does not trigger change handling.
 * Output: none (void).
 */
static void SetLaunchControl()
{
    bool wasUpdating = g_updating;
    g_updating = true;
    SYSTEMTIME st = g.launch;
    SendMessageW(g_hLaunch, DTM_SETSYSTEMTIME, GDT_VALID, (LPARAM)&st);
    g_updating = wasUpdating;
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
void SyncControlsFromSettings()
{
    g_updating = true;

    int i = (int)SendMessageW(g_hFont, CB_FINDSTRINGEXACT, (WPARAM)-1, (LPARAM)g.fontName);
    if (i == CB_ERR) i = (int)SendMessageW(g_hFont, CB_ADDSTRING, 0, (LPARAM)g.fontName);
    SendMessageW(g_hFont, CB_SETCURSEL, i, 0);

    SendMessageW(g_hSizeUd, UDM_SETPOS32, 0, g.fontSize);
    SendMessageW(g_hMetScaleUd, UDM_SETPOS32, 0, g.metScale);
    SendMessageW(g_hGmtAdjUd, UDM_SETPOS32, 0, g.gmtAdjust);
    SendMessageW(g_hAutoFit, BM_SETCHECK, g.autoFit ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_hShowMet, BM_SETCHECK, g.showMet ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_hLocal, BM_SETCHECK, g.useLocal ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_hStartFs, BM_SETCHECK, g.startFullscreen ? BST_CHECKED : BST_UNCHECKED, 0);
    UpdateEnables();
    SetLaunchControl();

    SendMessageW(g_hSeconds, BM_SETCHECK, g.showSeconds ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(g_hH12, BM_SETCHECK, g.use24h ? BST_UNCHECKED : BST_CHECKED, 0);
    SendMessageW(g_hH24, BM_SETCHECK, g.use24h ? BST_CHECKED : BST_UNCHECKED, 0);

    SetAddressControl();

    SendMessageW(g_hPingEn, BM_SETCHECK, g.pingEnabled ? BST_CHECKED : BST_UNCHECKED, 0);
    EnableWindow(g_hPingNow, g.pingEnabled);
    SendMessageW(g_hIntUd, UDM_SETPOS32, 0, g.intervalSec);

    CheckMenuItem(g_hMenu, IDM_AUTOSAVE, MF_BYCOMMAND | (g.saveOnExit ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(g_hMenu, IDM_CENTER, MF_BYCOMMAND | (g.centerOffscreen ? MF_CHECKED : MF_UNCHECKED));
    CheckMenuItem(g_hMenu, IDM_SHOWPANEL, MF_BYCOMMAND | (g.showPanel ? MF_CHECKED : MF_UNCHECKED));

    g_updating = false;

    InvalidateRect(g_hwnd, NULL, FALSE);
    for (auto& c : g_ctls) {
        int id = GetDlgCtrlID(c.h);
        if (id == CID_TEXTCOLOR || id == CID_SEPCOLOR || id == CID_BGCOLOR || id == CID_ONCOLOR || id == CID_OFFCOLOR)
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
void SyncAddressFromControl()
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
void PanelOrigin(HWND hwnd, int* x0, int* y0)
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
void DrawGroupFrame(HDC hdc, int x, int y, int w, int h, const wchar_t* caption)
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
void LayoutControls(HWND hwnd)
{
    int x0, y0;
    PanelOrigin(hwnd, &x0, &y0);
    UINT vis = PanelShown() ? SWP_SHOWWINDOW : SWP_HIDEWINDOW;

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
    SendMessageW(g_hMetScaleUd, UDM_SETBUDDY, (WPARAM)g_hMetScale, 0);
    SendMessageW(g_hGmtAdjUd, UDM_SETBUDDY, (WPARAM)g_hGmtAdj, 0);
    SendMessageW(g_hGmtAdjUd, UDM_SETPOS32, 0, g.gmtAdjust);
    SendMessageW(g_hSizeUd, UDM_SETPOS32, 0, g.fontSize);
    SendMessageW(g_hMetScaleUd, UDM_SETPOS32, 0, g.metScale);
    SendMessageW(g_hIntUd, UDM_SETPOS32, 0, g.intervalSec);
    g_updating = false;

    for (auto& c : g_ctls)
        if (!c.mv) ShowWindow(c.h, PanelShown() ? SW_SHOWNOACTIVATE : SW_HIDE);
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
void CreateControls(HWND hwnd)
{
    const DWORD TAB = WS_TABSTOP;
    const DWORD LBL = SS_LEFT | SS_NOPREFIX;

    // The "Clock" and "Ping" group frames are drawn by DrawGroupFrame() in
    // WM_PAINT rather than with BS_GROUPBOX controls, which leave their
    // interiors unpainted when the parent window clips its children.

    // --- Clock group
    AddCtl(hwnd, L"STATIC", L"Font:", LBL, 18, 26, 34, 16, 0);
    g_hFont = AddCtl(hwnd, L"COMBOBOX", L"", CBS_DROPDOWNLIST | CBS_SORT | WS_VSCROLL | TAB,
                     54, 22, 148, 300, CID_FONT);
    AddCtl(hwnd, L"STATIC", L"GMT size:", LBL, 208, 26, 60, 16, 0);
    g_hSize = AddCtl(hwnd, L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL | TAB, 270, 22, 60, 22, CID_SIZE,
                     WS_EX_CLIENTEDGE);
    g_hSizeUd = AddCtl(hwnd, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
                       0, 0, 0, 0, CID_SIZE_UD, 0, false);
    AddCtl(hwnd, L"STATIC", L"px", LBL, 338, 26, 24, 16, 0);

    g_hAutoFit = AddCtl(hwnd, L"BUTTON", L"Auto-fit to window", BS_AUTOCHECKBOX | TAB, 18, 52, 140, 20, CID_AUTOFIT);
    AddCtl(hwnd, L"BUTTON", L"Text color",  BS_OWNERDRAW | TAB, 162, 50, 100, 24, CID_TEXTCOLOR);
    AddCtl(hwnd, L"BUTTON", L"Background",  BS_OWNERDRAW | TAB, 268, 50, 104, 24, CID_BGCOLOR);

    g_hSeconds = AddCtl(hwnd, L"BUTTON", L"Show seconds", BS_AUTOCHECKBOX | TAB, 18, 80, 100, 20, CID_SECONDS);
    g_hH12 = AddCtl(hwnd, L"BUTTON", L"12-hour", BS_AUTORADIOBUTTON | WS_GROUP | TAB, 124, 80, 70, 20, CID_H12);
    g_hH24 = AddCtl(hwnd, L"BUTTON", L"24-hour", BS_AUTORADIOBUTTON, 198, 80, 70, 20, CID_H24);
    AddCtl(hwnd, L"BUTTON", L"Colon color", BS_OWNERDRAW | TAB, 268, 78, 104, 24, CID_SEPCOLOR);
    g_hLocal = AddCtl(hwnd, L"BUTTON", L"Show local time instead of GMT", BS_AUTOCHECKBOX | TAB, 18, 108, 190, 20, CID_LOCAL);
    g_hStartFs = AddCtl(hwnd, L"BUTTON", L"Start in full screen", BS_AUTOCHECKBOX | TAB, 214, 108, 156, 20, CID_STARTFS);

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

    // --- Mission Elapsed Time group
    g_hShowMet = AddCtl(hwnd, L"BUTTON", L"Show MET", BS_AUTOCHECKBOX | TAB, 18, 160, 92, 20, CID_METSHOW);
    AddCtl(hwnd, L"STATIC", L"Launch (GMT):", LBL, 122, 164, 84, 16, 0);
    g_hLaunch = AddCtl(hwnd, DATETIMEPICK_CLASSW, L"", DTS_UPDOWN | TAB, 208, 156, 230, 24, CID_LAUNCH);
    SendMessageW(g_hLaunch, DTM_SETFORMATW, 0, (LPARAM)L"yyyy-MM-dd  HH:mm:ss' GMT'");
    AddCtl(hwnd, L"STATIC", L"MET size:", LBL, 446, 164, 58, 16, 0);
    g_hMetScale = AddCtl(hwnd, L"EDIT", L"", ES_NUMBER | ES_AUTOHSCROLL | TAB, 506, 160, 60, 22, CID_METSCALE,
                         WS_EX_CLIENTEDGE);
    g_hMetScaleUd = AddCtl(hwnd, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
                           0, 0, 0, 0, CID_METSCALE_UD, 0, false);
    AddCtl(hwnd, L"STATIC", L"% of GMT", LBL, 572, 164, 60, 16, 0);
    AddCtl(hwnd, L"STATIC", L"GMT adj (s):", LBL, 636, 164, 66, 16, 0);
    // No ES_NUMBER here: the adjustment may be negative, so the box must accept "-".
    g_hGmtAdj = AddCtl(hwnd, L"EDIT", L"", ES_AUTOHSCROLL | TAB, 704, 160, 46, 22, CID_GMTADJ, WS_EX_CLIENTEDGE);
    g_hGmtAdjUd = AddCtl(hwnd, UPDOWN_CLASSW, L"", UDS_SETBUDDYINT | UDS_ALIGNRIGHT | UDS_ARROWKEYS | UDS_NOTHOUSANDS,
                         0, 0, 0, 0, CID_GMTADJ_UD, 0, false);

    // --- Bottom row
    AddCtl(hwnd, L"BUTTON", L"Save settings", BS_PUSHBUTTON | TAB, 8,   192, 120, 24, CID_SAVE);
    AddCtl(hwnd, L"BUTTON", L"Load settings", BS_PUSHBUTTON | TAB, 134, 192, 120, 24, CID_LOAD);
    g_hStatus = AddCtl(hwnd, L"STATIC", L"", LBL, 270, 197, 250, 18, CID_STATUS);
    g_hCount  = AddCtl(hwnd, L"STATIC", L"", LBL, 526, 197, 230, 18, CID_COUNTDOWN);

    // Attach each spin control to its edit box *before* any value is set, so the
    // value is written into the edit box.
    SendMessageW(g_hSizeUd, UDM_SETBUDDY, (WPARAM)g_hSize, 0);
    SendMessageW(g_hIntUd,  UDM_SETBUDDY, (WPARAM)g_hInterval, 0);
    SendMessageW(g_hMetScaleUd, UDM_SETBUDDY, (WPARAM)g_hMetScale, 0);
    SendMessageW(g_hGmtAdjUd, UDM_SETBUDDY, (WPARAM)g_hGmtAdj, 0);
    SendMessageW(g_hGmtAdjUd, UDM_SETRANGE32, MIN_GMT_ADJ, MAX_GMT_ADJ);
    SendMessageW(g_hSizeUd, UDM_SETRANGE32, MIN_FONT, MAX_FONT);
    SendMessageW(g_hMetScaleUd, UDM_SETRANGE32, MIN_MET_PCT, MAX_MET_PCT);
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
 * @brief  Show the Windows color chooser dialog.
 *
 * @param[in]     owner  Owner window of the dialog.
 * @param[in,out] c      On entry the initial color; on success the chosen color.
 * @return true if the user chose a color; false if cancelled.
 */
bool PickColor(HWND owner, COLORREF& c)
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
 * @param[in] id  Control ID (CID_TEXTCOLOR, CID_SEPCOLOR, CID_BGCOLOR,
 *                CID_ONCOLOR or CID_OFFCOLOR).
 * @return Pointer to the matching color in the global settings, or nullptr if
 *         @p id is not a color button.
 */
COLORREF* ColorForId(int id)
{
    switch (id) {
    case CID_TEXTCOLOR: return &g.textColor;
    case CID_SEPCOLOR:  return &g.sepColor;
    case CID_BGCOLOR:   return &g.bgColor;
    case CID_ONCOLOR:   return &g.onColor;
    case CID_OFFCOLOR:  return &g.offColor;
    }
    return nullptr;
}

/**
 * @brief  Owner-draw a push button that shows a color swatch beside its label.
 *
 * @param[in] di     DRAWITEMSTRUCT supplied by WM_DRAWITEM.
 * @param[in] color  Color shown in the swatch.
 * Output: none (void).
 */
void DrawColorButton(const DRAWITEMSTRUCT* di, COLORREF color)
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

/**
 * @brief  Flip one on/off display option exactly as if the user had clicked its check box.
 *
 * Used by the keyboard shortcuts and the View menu, so they work without the
 * settings window being shown (the controls still exist when hidden).  The
 * check box is flipped and the usual WM_COMMAND is sent to @p hwnd, so every
 * path ends in the same handler.
 *
 * @param[in] hwnd       Main window handle.
 * @param[in] controlId  CID_METSHOW, CID_SECONDS, CID_AUTOFIT, CID_LOCAL or CID_H24
 *                       (the last one toggles between 12-hour and 24-hour time).
 * Output: none (void).
 */
void ToggleOption(HWND hwnd, int controlId)
{
    HWND h = NULL;
    switch (controlId) {
    case CID_METSHOW: h = g_hShowMet; break;
    case CID_SECONDS: h = g_hSeconds; break;
    case CID_AUTOFIT: h = g_hAutoFit; break;
    case CID_LOCAL:   h = g_hLocal;   break;
    case CID_H24: {
        bool to24 = !g.use24h;
        SendMessageW(g_hH24, BM_SETCHECK, to24 ? BST_CHECKED : BST_UNCHECKED, 0);
        SendMessageW(g_hH12, BM_SETCHECK, to24 ? BST_UNCHECKED : BST_CHECKED, 0);
        SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(CID_H24, BN_CLICKED), 0);
        return;
    }
    default: return;
    }
    bool on = SendMessageW(h, BM_GETCHECK, 0, 0) != BST_CHECKED;
    SendMessageW(h, BM_SETCHECK, on ? BST_CHECKED : BST_UNCHECKED, 0);
    SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(controlId, BN_CLICKED), 0);
}

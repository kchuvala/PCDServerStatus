/**
 * @file    display.cpp
 * @brief   The clock display: the GMT time and the MET, their captions, auto-fit and painting.
 * @ingroup mod_display
 */
#include "display.h"
#include "settings.h"
#include "timefmt.h"
#include "ping.h"
#include "address.h"
#include "dpi.h"

bool      g_fitChanged = false;

/**
 * @brief  The current GMT (UTC) time plus the user's adjustment g.gmtAdjust.
 *
 * Some GMT clocks ignore leap seconds; the adjustment lets this clock be
 * brought into step with them.  The same adjusted time drives the MET, so the
 * two displays always agree.
 *
 * @param[out] st  Receives the adjusted time as a SYSTEMTIME (may be NULL).
 * @param[out] ft  Receives the adjusted time as a FILETIME (may be NULL).
 * Output: none (void); see the out parameters.
 */
static void AdjustedNow(SYSTEMTIME* st, FILETIME* ft)
{
    FILETIME f; GetSystemTimeAsFileTime(&f);
    ULARGE_INTEGER u; u.LowPart = f.dwLowDateTime; u.HighPart = f.dwHighDateTime;
    u.QuadPart = (ULONGLONG)((LONGLONG)u.QuadPart + (LONGLONG)g.gmtAdjust * 10000000LL);
    f.dwLowDateTime = u.LowPart; f.dwHighDateTime = u.HighPart;
    if (ft) *ft = f;
    if (st) FileTimeToSystemTime(&f, st);
}

/**
 * @brief  Text of the main clock for the current time, using the current settings:
 *         the GMT time (plus the adjustment), or the local system time when
 *         "local time" is selected.
 *
 * @param[out] buf  Destination buffer, always NUL-terminated.
 * @param[in]  n    Size of @p buf in wide characters.
 * Output: none (void).
 */
void GmtText(wchar_t* buf, size_t n)
{
    SYSTEMTIME st;
    if (g.useLocal) GetLocalTime(&st);        // the system's local time, exactly as the PC shows it
    else            AdjustedNow(&st, NULL);   // GMT / UTC plus the user's adjustment
    FormatGmt(st, g.use24h, g.showSeconds, buf, n);
}

/**
 * @brief  Text of the Mission Elapsed Time for the current time, using the current settings.
 *
 * @param[out] buf  Destination buffer, always NUL-terminated.
 * @param[in]  n    Size of @p buf in wide characters.
 * Output: none (void).
 */
void MetText(wchar_t* buf, size_t n)
{
    FILETIME now; AdjustedNow(NULL, &now);
    FormatMet(now, g.launch, g.showSeconds, buf, n);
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
COLORREF CurrentBg()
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
RECT DisplayRect(HWND hwnd)
{
    RECT rc; GetClientRect(hwnd, &rc);
    if (PanelShown()) rc.bottom -= UiScale(PANEL_H);
    if (rc.bottom < rc.top) rc.bottom = rc.top;
    return rc;
}

/**
 * @brief  Request a repaint of the clock display area (not the control panel).
 *
 * @param[in] hwnd  Main window handle.
 * Output: none (void).
 */
void InvalidateDisplay(HWND hwnd)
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
HFONT MakeFont(int px, const wchar_t* face)
{
    return CreateFontW(-px, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       VARIABLE_PITCH | FF_DONTCARE, face);
}

/** One line of the clock display: a small caption ("GMT"/"MET") above a large time. */
struct DisplayBlock {
    const wchar_t* caption;    ///< Caption text drawn above the time.
    wchar_t        text[48];   ///< The time text.
    int            size;       ///< Font height of the time, in physical pixels.
    int            capH;       ///< Measured height of the caption line, in physical pixels.
    int            textW;      ///< Measured width of the time text.
    int            textH;      ///< Measured height of the time text.
};

/** Space between two display blocks, in 96-DPI pixels. */
static const int BLOCK_GAP = 6;

/**
 * @brief  Font height of the MET for a given GMT font height.
 *
 * @param[in] gmtPx  GMT font height in physical pixels.
 * @return @p gmtPx times g.metScale percent, limited to MIN_FONT..MAX_FONT (scaled to the DPI).
 */
static int MetSize(int gmtPx)
{
    return Clamp(MulDiv(gmtPx, g.metScale, 100), Scale(MIN_FONT), Scale(MAX_FONT));
}

/**
 * @brief  Choose the caption font height for a time font height.
 *
 * @param[in] size  Time font height in physical pixels.
 * @return Caption font height in physical pixels (about 18% of @p size, limited).
 */
static int CaptionSize(int size)
{
    return Clamp(MulDiv(size, 18, 100), Scale(11), Scale(60));
}

/**
 * @brief  Measure a display block at its current size.
 *
 * Fills in DisplayBlock::capH, DisplayBlock::textW and DisplayBlock::textH.
 *
 * @param[in]     hdc  Device context used to measure text.
 * @param[in,out] b    The block; its size, caption and text must be set.
 * Output: none (void); the measurements are stored in @p b.
 */
static void MeasureBlock(HDC hdc, DisplayBlock& b)
{
    SIZE sz = {};
    HFONT f = MakeFont(b.size, g.fontName);
    HGDIOBJ o = SelectObject(hdc, f);
    GetTextExtentPoint32W(hdc, b.text, (int)wcslen(b.text), &sz);
    b.textW = sz.cx; b.textH = sz.cy;
    SelectObject(hdc, o);
    DeleteObject(f);

    HFONT cf = MakeFont(CaptionSize(b.size), g.fontName);
    o = SelectObject(hdc, cf);
    GetTextExtentPoint32W(hdc, b.caption, (int)wcslen(b.caption), &sz);
    b.capH = sz.cy;
    SelectObject(hdc, o);
    DeleteObject(cf);
}

/**
 * @brief  Total height of a stack of display blocks, including the gaps.
 *
 * @param[in] b  The measured blocks.
 * @param[in] n  Number of blocks.
 * @return Height in physical pixels.
 */
static int StackHeight(const DisplayBlock* b, int n)
{
    int h = 0;
    for (int i = 0; i < n; i++) h += b[i].capH + b[i].textH;
    return h + (n - 1) * Scale(BLOCK_GAP);
}

/**
 * @brief  Choose the largest sizes at which all the display blocks fit.
 *
 * The first block (GMT) gets size s; each further block (MET) gets s times
 * g.metScale percent of that.  A binary search finds
 * the largest s (limited to MIN_FONT..MAX_FONT) for which every time fits the
 * width and the whole stack fits the height of the rectangle, leaving a margin.
 * On return the blocks hold the chosen sizes and are measured.
 *
 * @param[in]     hdc  Device context used to measure text.
 * @param[in]     r    Rectangle the blocks must fit within, physical pixels.
 * @param[in,out] b    The blocks (caption and text set).
 * @param[in]     n    Number of blocks (1 or 2).
 * Output: none (void); sizes and measurements are stored in @p b.
 */
static void FitBlocks(HDC hdc, const RECT& r, DisplayBlock* b, int n)
{
    int aw = (int)((r.right - r.left) * 0.96) - Scale(8);
    int ah = (int)((r.bottom - r.top) * 0.94) - Scale(4);
    int minPx = Scale(MIN_FONT), maxPx = Scale(MAX_FONT);
    int lo = minPx, hi = maxPx, best = minPx;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        bool fits = true;
        for (int i = 0; i < n; i++) {
            b[i].size = i == 0 ? mid : MetSize(mid);
            MeasureBlock(hdc, b[i]);
            if (b[i].textW > aw) fits = false;
        }
        if (fits && StackHeight(b, n) > ah) fits = false;
        if (fits) { best = mid; lo = mid + 1; } else hi = mid - 1;
    }
    for (int i = 0; i < n; i++) {
        b[i].size = i == 0 ? best : MetSize(best);
        MeasureBlock(hdc, b[i]);
    }
}

/**
 * @brief  Draw a time string centered between two x positions, with the colons and
 *         any leading "T+" / "T-" prefix in g.sepColor and the rest in @p digitColor.
 *
 * The text is drawn in runs of one color each, laid out left to right from the
 * total measured width so the whole string stays centered.  The font to use must
 * already be selected into @p hdc.
 *
 * @param[in] hdc         Device context (font selected, background mode transparent).
 * @param[in] left        Left edge of the area to center in.
 * @param[in] right       Right edge of the area to center in.
 * @param[in] top         Top y coordinate of the text.
 * @param[in] text        The time text, e.g. L"10:06:57 PM" or L"T+354:22:06:57".
 * @param[in] digitColor  Color for everything except the colons and the prefix.
 * Output: none (void).
 */
static void DrawTimeText(HDC hdc, int left, int right, int top, const wchar_t* text, COLORREF digitColor)
{
    int len = (int)wcslen(text);
    if (len == 0) return;
    int prefix = (text[0] == L'T' && len > 1 && (text[1] == L'+' || text[1] == L'-')) ? 2 : 0;

    SIZE total;
    GetTextExtentPoint32W(hdc, text, len, &total);
    int x = left + ((right - left) - total.cx) / 2;

    int i = 0;
    while (i < len) {
        bool sep = (i < prefix) || text[i] == L':';
        int j = i + 1;
        while (j < len && (((j < prefix) || text[j] == L':') == sep)) j++;
        SetTextColor(hdc, sep ? g.sepColor : digitColor);
        TextOutW(hdc, x, top, text + i, j - i);
        SIZE sz;
        GetTextExtentPoint32W(hdc, text + i, j - i, &sz);
        x += sz.cx;
        i = j;
    }
}

/**
 * @brief  Draw the clock display (background, ping status line, GMT time and MET).
 *
 * Rendering is double-buffered to avoid flicker.  When auto-fit is on, the
 * font sizes are recomputed for the available area.
 *
 * @param[in] hdc   Device context of the window.
 * @param[in] disp  Display rectangle (see DisplayRect()).
 * Output: none (void).
 */
void PaintDisplay(HDC hdc, const RECT& disp)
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

    // The blocks to draw, top to bottom: GMT, then (optionally) MET.
    // g.fontSize is kept in 96-DPI pixels; the fonts actually drawn are in
    // physical pixels.  The MET (and its caption) is g.metScale percent of the
    // GMT size.  Auto-fit works in physical pixels, fitting both, and records
    // the GMT result back in 96-DPI units.
    DisplayBlock blk[2];
    int nb = 0;
    blk[nb].caption = g.useLocal ? L"LOCAL" : L"GMT"; GmtText(blk[nb].text, 48); blk[nb].size = Scale(g.fontSize); nb++;
    if (g.showMet) { blk[nb].caption = L"MET"; MetText(blk[nb].text, 48); blk[nb].size = MetSize(Scale(g.fontSize)); nb++; }

    if (g.autoFit) {
        FitBlocks(mem, tr, blk, nb);
        int logical = Clamp(MulDiv(blk[0].size, BASE_DPI, (int)g_dpi), MIN_FONT, MAX_FONT);
        if (logical != g.fontSize) { g.fontSize = logical; g_fitChanged = true; }
    } else {
        for (int i = 0; i < nb; i++) MeasureBlock(mem, blk[i]);
    }

    // Captions are drawn in a dimmed version of the text color.
    COLORREF bg = CurrentBg(), fg = g.textColor;
    COLORREF dim = RGB((GetRValue(fg) * 70 + GetRValue(bg) * 30) / 100,
                       (GetGValue(fg) * 70 + GetGValue(bg) * 30) / 100,
                       (GetBValue(fg) * 70 + GetBValue(bg) * 30) / 100);

    int y = tr.top + ((tr.bottom - tr.top) - StackHeight(blk, nb)) / 2;   // center the stack vertically
    for (int i = 0; i < nb; i++) {
        HFONT cf = MakeFont(CaptionSize(blk[i].size), g.fontName);
        HGDIOBJ of = SelectObject(mem, cf);
        SetTextColor(mem, dim);
        RECT cr = { tr.left, y, tr.right, y + blk[i].capH };
        DrawTextW(mem, blk[i].caption, -1, &cr, DT_CENTER | DT_TOP | DT_SINGLELINE | DT_NOPREFIX | DT_NOCLIP);
        SelectObject(mem, of);
        DeleteObject(cf);
        y += blk[i].capH;

        HFONT f = MakeFont(blk[i].size, g.fontName);
        of = SelectObject(mem, f);
        SetTextColor(mem, fg);
        DrawTimeText(mem, tr.left, tr.right, y, blk[i].text, fg);
        SelectObject(mem, of);
        DeleteObject(f);
        y += blk[i].textH + Scale(BLOCK_GAP);
    }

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

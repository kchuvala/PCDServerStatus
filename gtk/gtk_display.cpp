/**
 * @file    gtk_display.cpp
 * @brief   The clock display (GTK): the GMT/local time and the MET with captions, auto-fit and the ping status line.
 * @ingroup mod_gtk
 *
 * Draws with Cairo and Pango.  The layout rules are the same as in the Win32 front end
 * (src/display.cpp): the blocks are stacked and centered, the MET is Settings::metScale
 * percent of the GMT size, captions are a dimmed version of the text color, and auto-fit
 * finds the largest size for which everything fits.  Sizes are in logical pixels;
 * GTK scales them for high-DPI displays itself.
 */
#include "app.h"
#include "clocktext.h"
#include "pingstate.h"
#include <pango/pangocairo.h>
#include <string.h>

bool g_fitChanged = false;

/// One block of the display: a caption above a line of time text.
struct DisplayBlock {
    const char*  caption;      ///< Caption text drawn above the time.
    std::wstring text;         ///< The time text.
    int          size;         ///< Font height of the time, in pixels.
    int          capH;         ///< Measured height of the caption line.
    int          textW;        ///< Measured width of the time text.
    int          textH;        ///< Measured height of the time text.
};

/// Vertical gap between the blocks, in pixels.
static const int BLOCK_GAP = 6;

/**
 * @brief  Create a Pango layout with the selected font at an exact pixel size.
 *
 * @param[in] cr      Cairo context to create the layout for.
 * @param[in] family  Font family name (UTF-8).
 * @param[in] px      Font height in pixels.
 * @return A new layout (release with g_object_unref()).
 */
static PangoLayout* MakeLayout(cairo_t* cr, const std::string& family, int px)
{
    PangoLayout* l = pango_cairo_create_layout(cr);
    PangoFontDescription* fd = pango_font_description_new();
    pango_font_description_set_family(fd, family.c_str());
    pango_font_description_set_absolute_size(fd, (double)px * PANGO_SCALE);
    pango_layout_set_font_description(l, fd);
    pango_font_description_free(fd);
    return l;
}

/**
 * @brief  Measure a piece of text.
 *
 * @param[in]  cr      Cairo context.
 * @param[in]  family  Font family (UTF-8).
 * @param[in]  px      Font height in pixels.
 * @param[in]  text    The text (UTF-8).
 * @param[out] w       Receives the width in pixels (may be NULL).
 * @param[out] h       Receives the height in pixels (may be NULL).
 * Output: none (void).
 */
static void MeasureText(cairo_t* cr, const std::string& family, int px, const std::string& text, int* w, int* h)
{
    PangoLayout* l = MakeLayout(cr, family, px);
    pango_layout_set_text(l, text.c_str(), -1);
    int lw = 0, lh = 0;
    pango_layout_get_pixel_size(l, &lw, &lh);
    g_object_unref(l);
    if (w) *w = lw;
    if (h) *h = lh;
}

/**
 * @brief  MET font height for a given GMT font height (Settings::metScale percent, within the allowed range).
 *
 * @param[in] gmtPx  GMT font height in pixels.
 * @return The MET font height in pixels.
 */
static int MetSize(int gmtPx) { return Clamp(gmtPx * g.metScale / 100, MIN_FONT, MAX_FONT); }

/**
 * @brief  Caption font height for a given time font height.
 *
 * @param[in] size  Time font height in pixels.
 * @return The caption font height in pixels.
 */
static int CaptionSize(int size) { return Clamp(size * 18 / 100, 11, 60); }

/**
 * @brief  Measure a block's time text and caption at its current size.
 *
 * @param[in]     cr      Cairo context.
 * @param[in,out] b       The block; its capH, textW and textH are filled in.
 * Output: none (void).
 */
static void MeasureBlock(cairo_t* cr, DisplayBlock& b)
{
    std::string family = U8(g.fontName);
    MeasureText(cr, family, b.size, U8(b.text), &b.textW, &b.textH);
    MeasureText(cr, family, CaptionSize(b.size), b.caption, NULL, &b.capH);
}

/**
 * @brief  @return The total height of @p n blocks stacked with gaps.
 *
 * @param[in] b  Second item.
 * @param[in] n  Number of blocks.
 */
static int StackHeight(const DisplayBlock* b, int n)
{
    int h = 0;
    for (int i = 0; i < n; i++) h += b[i].capH + b[i].textH;
    return h + (n - 1) * BLOCK_GAP;
}

/**
 * @brief  Choose the largest GMT font size for which every block fits the area (auto-fit).
 *
 * A binary search over the allowed range, measuring the real text; the MET block is
 * always Settings::metScale percent of the GMT block.
 *
 * @param[in]     cr  Cairo context.
 * @param[in]     w   Available width in pixels.
 * @param[in]     h   Available height in pixels.
 * @param[in,out] b   The blocks; their sizes and measurements are set.
 * @param[in]     n   Number of blocks.
 * Output: none (void).
 */
static void FitBlocks(cairo_t* cr, int w, int h, DisplayBlock* b, int n)
{
    int aw = (int)(w * 0.96) - 8;
    int ah = (int)(h * 0.94) - 4;
    int lo = MIN_FONT, hi = MAX_FONT, best = MIN_FONT;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        bool fits = true;
        for (int i = 0; i < n; i++) {
            b[i].size = i == 0 ? mid : MetSize(mid);
            MeasureBlock(cr, b[i]);
            if (b[i].textW > aw) fits = false;
        }
        if (fits && StackHeight(b, n) > ah) fits = false;
        if (fits) { best = mid; lo = mid + 1; } else hi = mid - 1;
    }
    for (int i = 0; i < n; i++) {
        b[i].size = i == 0 ? best : MetSize(best);
        MeasureBlock(cr, b[i]);
    }
}

/**
 * @brief  Set the Cairo source color from a COLORREF.
 *
 * @param[in] cr  Cairo context.
 * @param[in] c   The color.
 * Output: none (void).
 */
static void SetColor(cairo_t* cr, COLORREF c)
{
    cairo_set_source_rgb(cr, GetRValue(c) / 255.0, GetGValue(c) / 255.0, GetBValue(c) / 255.0);
}

/**
 * @brief  Draw a line of time text centered between @p left and @p right.
 *
 * The colons and the MET "T+" / "T-" prefix are drawn in Settings::sepColor, the rest in
 * @p digitColor.
 *
 * @param[in] cr          Cairo context.
 * @param[in] family      Font family (UTF-8).
 * @param[in] px          Font height in pixels.
 * @param[in] left        Left edge of the area.
 * @param[in] right       Right edge of the area.
 * @param[in] top         Top of the text.
 * @param[in] text        The time text.
 * @param[in] digitColor  Color of the digits.
 * Output: none (void).
 */
static void DrawTimeText(cairo_t* cr, const std::string& family, int px, int left, int right, int top,
                         const std::wstring& text, COLORREF digitColor)
{
    int len = (int)text.size();
    if (len == 0) return;
    int prefix = (text[0] == L'T' && len > 1 && (text[1] == L'+' || text[1] == L'-')) ? 2 : 0;

    int total = 0;
    MeasureText(cr, family, px, U8(text), &total, NULL);
    int x = left + ((right - left) - total) / 2;

    int i = 0;
    while (i < len) {
        bool sep = (i < prefix) || text[i] == L':';
        int j = i + 1;
        while (j < len && (((j < prefix) || text[j] == L':') == sep)) j++;
        std::string run = U8(text.substr(i, j - i));
        PangoLayout* l = MakeLayout(cr, family, px);
        pango_layout_set_text(l, run.c_str(), -1);
        int rw = 0;
        pango_layout_get_pixel_size(l, &rw, NULL);
        SetColor(cr, sep ? g.sepColor : digitColor);
        cairo_move_to(cr, x, top);
        pango_cairo_show_layout(cr, l);
        g_object_unref(l);
        x += rw;
        i = j;
    }
}

/**
 * @brief  Draw a piece of text centered in a rectangle.
 *
 * @param[in] cr      Cairo context.
 * @param[in] family  Font family (UTF-8).
 * @param[in] px      Font height in pixels.
 * @param[in] text    The text (UTF-8).
 * @param[in] x       Left edge of the rectangle.
 * @param[in] y       Top of the rectangle.
 * @param[in] w       Width of the rectangle.
 * @param[in] h       Height of the rectangle (the text is centered vertically in it).
 * Output: none (void).
 */
static void DrawCentered(cairo_t* cr, const std::string& family, int px, const std::string& text,
                         int x, int y, int w, int h)
{
    PangoLayout* l = MakeLayout(cr, family, px);
    pango_layout_set_text(l, text.c_str(), -1);
    pango_layout_set_width(l, w * PANGO_SCALE);
    pango_layout_set_ellipsize(l, PANGO_ELLIPSIZE_END);
    pango_layout_set_alignment(l, PANGO_ALIGN_CENTER);
    int lw = 0, lh = 0;
    pango_layout_get_pixel_size(l, &lw, &lh);
    cairo_move_to(cr, x, y + (h - lh) / 2);
    pango_cairo_show_layout(cr, l);
    g_object_unref(l);
}

/**
 * @brief  The drawing area's "draw" handler: paint the whole clock display.
 *
 * @param[in] w     The drawing area.
 * @param[in] cr    Cairo context to draw on.
 * @param[in] data  Unused.
 * @return FALSE (let other handlers run).
 */
gboolean DrawClock(GtkWidget* w, cairo_t* cr, gpointer)
{
    int W = gtk_widget_get_allocated_width(w), H = gtk_widget_get_allocated_height(w);
    COLORREF bg = CurrentBg(), fg = g.textColor;
    SetColor(cr, bg);
    cairo_rectangle(cr, 0, 0, W, H);
    cairo_fill(cr);
    if (W <= 0 || H <= 0) return FALSE;

    std::string family = U8(g.fontName);
    int topArea = 0, areaH = H;
    if (g.pingEnabled && H > STATUS_H * 2) {
        areaH = H - STATUS_H;
        SetColor(cr, fg);
        DrawCentered(cr, "Sans", 16, U8(PingStatusLine(GetTickCount64())), 0, H - STATUS_H, W, STATUS_H);
    }

    // The blocks to draw, top to bottom: GMT (or local time), then (optionally) the MET.
    DisplayBlock blk[2];
    int nb = 0;
    blk[nb].caption = g.useLocal ? "LOCAL" : "GMT";
    { wchar_t t[48]; GmtText(t, 48); blk[nb].text = t; }
    blk[nb].size = g.fontSize; nb++;
    if (g.showMet) {
        blk[nb].caption = "MET";
        wchar_t t[48]; MetText(t, 48); blk[nb].text = t;
        blk[nb].size = MetSize(g.fontSize); nb++;
    }

    if (g.autoFit) {
        FitBlocks(cr, W, areaH, blk, nb);
        int logical = Clamp(blk[0].size, MIN_FONT, MAX_FONT);
        if (logical != g.fontSize) { g.fontSize = logical; g_fitChanged = true; }
    } else {
        for (int i = 0; i < nb; i++) MeasureBlock(cr, blk[i]);
    }

    // Captions are drawn in a dimmed version of the text color.
    COLORREF dim = RGB((GetRValue(fg) * 70 + GetRValue(bg) * 30) / 100,
                       (GetGValue(fg) * 70 + GetGValue(bg) * 30) / 100,
                       (GetBValue(fg) * 70 + GetBValue(bg) * 30) / 100);

    int y = topArea + (areaH - StackHeight(blk, nb)) / 2;       // center the stack vertically
    for (int i = 0; i < nb; i++) {
        SetColor(cr, dim);
        DrawCentered(cr, family, CaptionSize(blk[i].size), blk[i].caption, 0, y, W, blk[i].capH);
        y += blk[i].capH;
        DrawTimeText(cr, family, blk[i].size, 0, W, y, blk[i].text, fg);
        y += blk[i].textH + BLOCK_GAP;
    }
    return FALSE;
}

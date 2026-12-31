/**
 * @file    placement.cpp
 * @brief   Window placement geometry (pure; no monitor or window calls).
 * @ingroup mod_placement
 */
#include "placement.h"

/**
 * @brief  Decide whether a window can still be seen and grabbed by the user.
 *
 * A window counts as reachable when its title-bar strip (the top @p titleH rows) overlaps
 * at least one of the given screen areas by at least @p minW pixels across and half
 * the strip's height down.  A window with only its bottom or a sliver of its edge showing
 * is therefore treated as off-screen, because it could not be dragged back.
 *
 * @param[in] win     Window rectangle, screen coordinates.
 * @param[in] areas   Array of screen areas (monitor work areas), screen coordinates.
 * @param[in] count   Number of entries in @p areas.
 * @param[in] titleH  Height of the title-bar strip, pixels.
 * @param[in] minW    Minimum visible width of the strip, pixels (reduced to the window width
 *                    for a window narrower than that).
 * @return true if the window is reachable on at least one area.
 */
bool IsWindowReachable(const RECT& win, const RECT* areas, int count, int titleH, int minW)
{
    if (win.right <= win.left || win.bottom <= win.top) return false;
    int winW = win.right - win.left;
    if (minW > winW) minW = winW;
    int stripBottom = win.top + titleH;
    if (stripBottom > win.bottom) stripBottom = win.bottom;
    int needH = (stripBottom - win.top) / 2;
    if (needH < 1) needH = 1;

    for (int i = 0; i < count; i++) {
        long l = win.left  > areas[i].left  ? win.left  : areas[i].left;
        long r = win.right < areas[i].right ? win.right : areas[i].right;
        long t = win.top   > areas[i].top   ? win.top   : areas[i].top;
        long b = stripBottom < areas[i].bottom ? stripBottom : areas[i].bottom;
        if (r - l >= minW && b - t >= needH) return true;
    }
    return false;
}

/**
 * @brief  Center a window of the given size in a screen area.
 *
 * A window larger than the area is reduced to the area's size first, so it fits entirely.
 *
 * @param[in] w     Window width, pixels.
 * @param[in] h     Window height, pixels.
 * @param[in] area  Screen area (monitor work area) to center in.
 * @return The window rectangle, in screen coordinates.
 */
RECT CenterInArea(int w, int h, const RECT& area)
{
    int aw = area.right - area.left, ah = area.bottom - area.top;
    if (w > aw) w = aw;
    if (h > ah) h = ah;
    RECT r;
    r.left   = area.left + (aw - w) / 2;
    r.top    = area.top  + (ah - h) / 2;
    r.right  = r.left + w;
    r.bottom = r.top + h;
    return r;
}

/**
 * @brief  Find the screen area nearest to a window.
 *
 * The area that overlaps the window most is chosen; if none overlaps, the area whose
 * rectangle is closest to the window's center.
 *
 * @param[in] win    Window rectangle, screen coordinates.
 * @param[in] areas  Array of screen areas (monitor work areas).
 * @param[in] count  Number of entries in @p areas.
 * @return Index of the nearest area, or -1 if @p count is 0.
 */
int NearestAreaIndex(const RECT& win, const RECT* areas, int count)
{
    int best = -1; long long bestScore = -1;
    long long cx = ((long long)win.left + win.right) / 2, cy = ((long long)win.top + win.bottom) / 2;
    for (int i = 0; i < count; i++) {
        long l = win.left  > areas[i].left  ? win.left  : areas[i].left;
        long r = win.right < areas[i].right ? win.right : areas[i].right;
        long t = win.top   > areas[i].top   ? win.top   : areas[i].top;
        long b = win.bottom < areas[i].bottom ? win.bottom : areas[i].bottom;
        long long overlap = (r > l && b > t) ? (long long)(r - l) * (b - t) : 0;
        if (overlap > 0) {                 // overlapping areas rank above all others
            long long score = (1LL << 62) + overlap;
            if (score > bestScore) { bestScore = score; best = i; }
            continue;
        }
        long long dx = cx < areas[i].left ? areas[i].left - cx : (cx > areas[i].right ? cx - areas[i].right : 0);
        long long dy = cy < areas[i].top  ? areas[i].top  - cy : (cy > areas[i].bottom ? cy - areas[i].bottom : 0);
        long long score = (1LL << 61) - (dx * dx + dy * dy);   // nearer is higher
        if (score > bestScore) { bestScore = score; best = i; }
    }
    return best;
}

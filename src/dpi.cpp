/**
 * @file    dpi.cpp
 * @brief   High-DPI support: DPI awareness, scaling helpers and the UI font.
 * @ingroup mod_dpi
 */
#include "dpi.h"

UINT g_dpi = BASE_DPI;

/**
 * @brief  Convert a length written for 96 DPI into physical pixels at the
 *         current DPI.
 *
 * @param[in] v  Length in 96-DPI pixels.
 * @return @p v scaled by g_dpi / 96, rounded.
 */
int Scale(int v)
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
int UiScale(int v)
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
void EnableDpiAwareness()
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
UINT GetWindowDpi(HWND hwnd)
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
UINT GetMonitorDpi(HMONITOR mon)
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
void AdjustRectForDpi(RECT* r, DWORD style, BOOL menu, UINT dpi)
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
HFONT CreateGuiFont(UINT dpi)
{
    LOGFONTW lf = {};
    GetObjectW(GetStockObject(DEFAULT_GUI_FONT), sizeof(lf), &lf);   // typeface of the UI font
    lf.lfHeight = -MulDiv(MulDiv(8, UI_ZOOM_PCT, 100), (int)dpi, 72);   // 8 pt, enlarged by UI_ZOOM_PCT
    lf.lfWidth  = 0;
    return CreateFontIndirectW(&lf);
}

/**
 * @file    dpi.h
 * @brief   High-DPI support: DPI awareness, scaling helpers and the UI font.
 * @ingroup mod_dpi
 *
 * All layout dimensions in the program are written for 96 DPI (100% scaling)
 * and converted to physical pixels with Scale() (display content) or UiScale()
 * (the control panel, which is additionally enlarged by UI_ZOOM_PCT).
 */
#pragma once
#include "common.h"

/** The DPI at which every layout dimension in this program is written (100% scaling). */
static const int BASE_DPI = 96;

#ifndef WM_DPICHANGED
/** Sent to a window when the DPI of the monitor it is on changes (Windows 8.1+). */
#define WM_DPICHANGED 0x02E0
#endif

/** DPI of the monitor the main window is currently on (96 = 100%, 144 = 150%, ...). */
extern UINT g_dpi;

int Scale(int v);
int UiScale(int v);
void EnableDpiAwareness();
UINT GetWindowDpi(HWND hwnd);
UINT GetMonitorDpi(HMONITOR mon);
void AdjustRectForDpi(RECT* r, DWORD style, BOOL menu, UINT dpi);
HFONT CreateGuiFont(UINT dpi);

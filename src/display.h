/**
 * @file    display.h
 * @brief   The clock display: the GMT time and the MET, their captions, auto-fit and painting.
 * @ingroup mod_display
 */
#pragma once
#include "common.h"

/** Set when auto-fit changed the font size during painting, so the size
 *  control can be updated once painting has finished. */
extern bool g_fitChanged;

COLORREF CurrentBg();
RECT DisplayRect(HWND hwnd);
void InvalidateDisplay(HWND hwnd);
HFONT MakeFont(int px, const wchar_t* face);
void PaintDisplay(HDC hdc, const RECT& disp);
void GmtText(wchar_t* buf, size_t n);
void MetText(wchar_t* buf, size_t n);

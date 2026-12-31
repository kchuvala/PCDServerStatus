/**
 * @file    display.h
 * @brief   The clock display: the GMT time and the MET, their captions, auto-fit and painting.
 * @ingroup mod_display
 */
#pragma once
#include "common.h"
#include "clocktext.h"

/** Set when auto-fit changed the font size during painting, so the size
 *  control can be updated once painting has finished. */
extern bool g_fitChanged;

RECT DisplayRect(HWND hwnd);
void InvalidateDisplay(HWND hwnd);
HFONT MakeFont(int px, const wchar_t* face);
void PaintDisplay(HDC hdc, const RECT& disp);

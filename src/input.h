/**
 * @file    input.h
 * @brief   Keyboard shortcuts and mouse-wheel handling.
 * @ingroup mod_input
 */
#pragma once
#include "common.h"

/** Amount by which the + and - keys (and one notch of the mouse wheel) change the MET size, in percentage points. */
static const int MET_SCALE_STEP = 5;

bool HandleMouseWheel(HWND hwnd, WPARAM wp);
bool HandleShortcut(HWND hwnd, wchar_t ch, LPARAM lp);
bool HandleShortcutKey(HWND hwnd, WPARAM vk, LPARAM lp);

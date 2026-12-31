/**
 * @file    clocktext.h
 * @brief   The texts shown on the clock: GMT (or local) time, MET, and the current background color.
 * @ingroup mod_display
 */
#pragma once
#include "platform.h"

void GmtText(wchar_t* buf, size_t n);
void MetText(wchar_t* buf, size_t n);
COLORREF CurrentBg();

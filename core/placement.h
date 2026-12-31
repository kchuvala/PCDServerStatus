/**
 * @file    placement.h
 * @brief   Window placement geometry: is a window reachable on the screen, and where to center it.
 * @ingroup mod_placement
 *
 * Pure functions of their arguments (the monitor work areas are passed in), so they can be
 * unit-tested without any monitors.
 */
#pragma once
#include "platform.h"

bool IsWindowReachable(const RECT& win, const RECT* areas, int count, int titleH, int minW);
RECT CenterInArea(int w, int h, const RECT& area);
int  NearestAreaIndex(const RECT& win, const RECT* areas, int count);

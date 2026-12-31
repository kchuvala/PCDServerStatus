/**
 * @file    ping.h
 * @brief   The ping monitor: ICMP echo on a worker thread, host-name resolution, schedule and status text.
 * @ingroup mod_ping
 *
 * The ping state, schedule and status text are in core/pingstate.h.
 */
#pragma once
#include "common.h"
#include "address.h"
#include "pingstate.h"

/**
 * Private window message posted by the ping thread when a ping finishes.
 * wParam = (generation << 1) | success flag; lParam = round-trip time in ms.
 */
static const UINT  WM_PING_DONE  = WM_APP + 1;

void StartPing(HWND hwnd);

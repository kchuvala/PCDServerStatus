/**
 * @file    ping.h
 * @brief   The ping monitor: ICMP echo on a worker thread, host-name resolution, schedule and status text.
 * @ingroup mod_ping
 *
 * Run-time ping state is owned by ping.cpp and shared through the globals declared here.
 */
#pragma once
#include "common.h"
#include "address.h"

/** Time to wait for an ICMP echo reply before the ping counts as failed, in ms. */
static const DWORD PING_TIMEOUT  = 3000;

/**
 * Private window message posted by the ping thread when a ping finishes.
 * wParam = (generation << 1) | success flag; lParam = round-trip time in ms.
 */
static const UINT  WM_PING_DONE  = WM_APP + 1;

/** Result of the most recent ping operation. */
enum PingState {
    PS_UNKNOWN,       ///< No result yet (or ping just restarted).
    PS_ONLINE,        ///< The last ping received a reply.
    PS_OFFLINE,       ///< The last ping timed out or failed.
    PS_INVALID        ///< The configured text is neither an IPv4 address nor a valid host name.
};

/** Outcome of one ping, posted to the window (allocated by the thread, freed by
 *  the window procedure). */
struct PingResult {
    DWORD gen;          ///< Value of g_pingGen when the ping was started.
    bool  ok;           ///< true if an echo reply was received.
    bool  unresolved;   ///< true if the host name could not be resolved to IPv4.
    DWORD rtt;          ///< Round-trip time in milliseconds (when ok).
    DWORD addr;         ///< IPv4 address pinged, network byte order (0 if unresolved).
};

/** Result of the most recent ping. */
extern PingState g_state;

/** Round-trip time of the last successful ping, in milliseconds. */
extern DWORD g_rtt;

/** true while a ping is in progress on the worker thread. */
extern bool g_pingBusy;

/** Ping generation counter; results from an older generation (for example, an
 *  address that has since been changed) are discarded. */
extern DWORD g_pingGen;

/** Tick count (GetTickCount64(), in ms) at which the next ping is due. */
extern ULONGLONG g_nextPing;

/** true if the last ping failed because the host name could not be resolved
 *  to an IPv4 address. */
extern bool g_unresolved;

/** IPv4 address (network byte order) the last ping was sent to; 0 if none. */
extern DWORD g_resolvedAddr;

void StartPing(HWND hwnd);
void RestartPingSchedule(ULONGLONG delayMs);
std::wstring CountdownText(ULONGLONG now);
std::wstring StatusWord();
std::wstring StatusLabelText();

/**
 * @file    pingstate.cpp
 * @brief   Ping state, schedule and status text (portable part of the ping monitor).
 * @ingroup mod_ping
 */
#include "pingstate.h"
#include "settings.h"
#include "timefmt.h"

PingState g_state      = PS_UNKNOWN;
DWORD     g_rtt        = 0;
bool      g_pingBusy   = false;
DWORD     g_pingGen    = 0;
ULONGLONG g_nextPing   = 0;
bool      g_unresolved = false;
DWORD     g_resolvedAddr = 0;

/**
 * @brief  Forget the current result and schedule the next ping.
 *
 * Bumps the generation so that a reply to an earlier ping (for example one sent to
 * an address that has since been changed) is discarded when it arrives.
 *
 * @param[in] delayMs  Milliseconds from now until the next ping is due (0 = at once).
 * Output: none (void).
 */
void RestartPingSchedule(ULONGLONG delayMs)
{
    g_pingGen++;
    g_state = PS_UNKNOWN;
    g_unresolved = false;
    g_resolvedAddr = 0;
    g_nextPing = GetTickCount64() + delayMs;
}

/**
 * @brief  Schedule the next ping one interval (Settings::intervalSec) from now.
 *
 * Output: none (void).
 */
void ScheduleNextPing()
{
    g_nextPing = GetTickCount64() + (ULONGLONG)g.intervalSec * 1000ULL;
}

/**
 * @brief  Record that the configured address is neither an IPv4 address nor a valid host name.
 *
 * Sets the INVALID state and schedules the next check.
 *
 * Output: none (void).
 */
void MarkAddressInvalid()
{
    g_state = PS_INVALID;
    g_unresolved = false;
    g_resolvedAddr = 0;
    ScheduleNextPing();
}

/**
 * @brief  Take over the outcome of a finished ping.
 *
 * Clears the busy flag.  A result is applied only if ping is still enabled and it
 * belongs to the current generation (not a stale reply for an old address); the next
 * ping is then scheduled one interval from now.
 *
 * @param[in] r  The result produced by the worker thread.
 * @return true if the result was applied (the display should be refreshed).
 */
bool ApplyPingResult(const PingResult& r)
{
    g_pingBusy = false;
    if (!g.pingEnabled) return false;
    if (r.gen != g_pingGen) return false;       // stale result for an old address
    g_state = r.ok ? PS_ONLINE : PS_OFFLINE;
    g_unresolved = r.unresolved;
    g_resolvedAddr = r.addr;
    g_rtt = r.rtt;
    ScheduleNextPing();
    return true;
}

/**
 * @brief  Build the "Next ping in ..." countdown text.
 *
 * @param[in] now  Current tick count in milliseconds (GetTickCount64()).
 * @return "Ping disabled", "Pinging..." or "Next ping in M:SS" (or H:MM:SS).
 */
std::wstring CountdownText(ULONGLONG now)
{
    if (!g.pingEnabled) return L"Ping disabled";
    if (g_pingBusy)     return L"Pinging...";
    LONGLONG ms = (LONGLONG)g_nextPing - (LONGLONG)now;
    ULONGLONG secs = ms <= 0 ? 0 : (ULONGLONG)((ms + 999) / 1000);
    return L"Next ping in " + FormatCountdown(secs);
}

/**
 * @brief  Build the status word for the last ping result.
 *
 * @return "ON-LINE (12 ms)", "ON-LINE (<1 ms)", "OFF-LINE", "OFF-LINE (host not found)",
 *         "INVALID HOST" or "checking...".
 */
std::wstring StatusWord()
{
    switch (g_state) {
    case PS_ONLINE: {
        wchar_t b[64];
        if (g_rtt == 0) return L"ON-LINE (<1 ms)";
        _snwprintf(b, 64, L"ON-LINE (%lu ms)", (unsigned long)g_rtt); b[63] = 0;
        return b;
    }
    case PS_OFFLINE: return g_unresolved ? L"OFF-LINE (host not found)" : L"OFF-LINE";
    case PS_INVALID: return L"INVALID HOST";
    default:         return L"checking...";
    }
}

/**
 * @brief  Build the control panel's status label text.
 *
 * @return "Status: " followed by the status word, or "Status: ping disabled".
 */
std::wstring StatusLabelText()
{
    return g.pingEnabled ? L"Status: " + StatusWord() : std::wstring(L"Status: ping disabled");
}

/**
 * @brief  Build the one-line ping status drawn under the clock.
 *
 * For a host name the resolved address is shown in brackets.
 *
 * @param[in] now  Current tick count in milliseconds (GetTickCount64()).
 * @return For example "Ping example.com [93.184.216.34]: ON-LINE (12 ms)   |   Next ping in 0:27".
 */
std::wstring PingStatusLine(ULONGLONG now)
{
    std::wstring target = g.address;
    if (g_resolvedAddr != 0 && ClassifyAddress(g.address, NULL) == ADDR_HOSTNAME)
        target += L" [" + AddrToText(g_resolvedAddr) + L"]";
    return L"Ping " + target + L": " + StatusWord() + L"   |   " + CountdownText(now);
}

/**
 * @file    clocktext.cpp
 * @brief   Builds the GMT / local time and MET texts and picks the background color.
 * @ingroup mod_display
 */
#include "clocktext.h"
#include "settings.h"
#include "timefmt.h"
#include "pingstate.h"

/**
 * @brief  Get the current GMT plus the user's adjustment (Settings::gmtAdjust).
 *
 * @param[out] st  Receives the adjusted time as a calendar date/time; may be NULL.
 * @param[out] ft  Receives the adjusted time as a FILETIME; may be NULL.
 * Output: none (void).
 */
static void AdjustedNow(SYSTEMTIME* st, FILETIME* ft)
{
    FILETIME f; GetSystemTimeAsFileTime(&f);
    ULARGE_INTEGER u; u.LowPart = f.dwLowDateTime; u.HighPart = f.dwHighDateTime;
    u.QuadPart = (ULONGLONG)((LONGLONG)u.QuadPart + (LONGLONG)g.gmtAdjust * 10000000LL);
    f.dwLowDateTime = u.LowPart; f.dwHighDateTime = u.HighPart;
    if (ft) *ft = f;
    if (st) FileTimeToSystemTime(&f, st);
}

/**
 * @brief  Build the text of the main clock: the GMT time, or the local time when
 *         Settings::useLocal is set.
 *
 * @param[out] buf  Receives the text.
 * @param[in]  n    Size of @p buf in characters.
 * Output: none (void).
 */
void GmtText(wchar_t* buf, size_t n)
{
    SYSTEMTIME st;
    if (g.useLocal) GetLocalTime(&st);        // the system's local time, exactly as the PC shows it
    else            AdjustedNow(&st, NULL);   // GMT / UTC plus the user's adjustment
    FormatGmt(st, g.use24h, g.showSeconds, buf, n);
}

/**
 * @brief  Build the Mission Elapsed Time text (always based on the adjusted GMT).
 *
 * @param[out] buf  Receives the text.
 * @param[in]  n    Size of @p buf in characters.
 * Output: none (void).
 */
void MetText(wchar_t* buf, size_t n)
{
    FILETIME now; AdjustedNow(NULL, &now);
    FormatMet(now, g.launch, g.showSeconds, buf, n);
}

/**
 * @brief  Get the window background color for the current ping state.
 *
 * @return The online color, the offline color, or the normal background color
 *         (ping disabled, no result yet, or an invalid host).
 */
COLORREF CurrentBg()
{
    if (g.pingEnabled) {
        if (g_state == PS_ONLINE)  return g.onColor;
        if (g_state == PS_OFFLINE) return g.offColor;
    }
    return g.bgColor;
}

/**
 * @file    timefmt.cpp
 * @brief   Time text: the GMT clock, the Mission Elapsed Time (MET), countdowns and the launch date/time.
 * @ingroup mod_timefmt
 */
#include "timefmt.h"

/**
 * @brief  Parse a launch date/time such as "2026-03-14 09:26:53".
 *
 * Accepted forms are YYYY-MM-DD, YYYY-MM-DD HH:MM and YYYY-MM-DD HH:MM:SS
 * (a 'T' may replace the blank before the time, and a trailing "GMT", "UTC" or
 * "Z" is ignored).  Omitted time fields are zero.  The date is checked for
 * validity (month, day of month, leap years).
 *
 * @param[in]  text  Text to parse.
 * @param[out] out   Receives the date/time (year..second) when valid.
 * @return true if @p text is a valid date/time; false otherwise (@p out is unchanged).
 */
bool ParseLaunchTime(const wchar_t* text, SYSTEMTIME* out)
{
    int v[6] = {0, 0, 0, 0, 0, 0};
    int n = 0;
    const wchar_t* p = text;
    while (*p == L' ') p++;
    while (n < 6 && *p >= L'0' && *p <= L'9') {
        int x = 0, digits = 0;
        while (*p >= L'0' && *p <= L'9') {
            if (++digits > 5) return false;
            x = x * 10 + (*p - L'0');
            p++;
        }
        v[n++] = x;
        wchar_t sep = *p;
        if (n <= 2 && sep == L'-')                         p++;
        else if (n == 3 && (sep == L' ' || sep == L'T'))   { while (*p == L' ' || *p == L'T') p++; }
        else if (n >= 4 && n < 6 && sep == L':')           p++;
        else break;
    }
    if (n != 3 && n != 5 && n != 6) return false;
    while (*p == L' ') p++;
    if (_wcsnicmp(p, L"GMT", 3) == 0 || _wcsnicmp(p, L"UTC", 3) == 0) p += 3;
    else if (*p == L'Z' || *p == L'z') p++;
    while (*p == L' ') p++;
    if (*p != 0) return false;

    SYSTEMTIME st = {};
    st.wYear = (WORD)v[0]; st.wMonth = (WORD)v[1]; st.wDay = (WORD)v[2];
    st.wHour = (WORD)v[3]; st.wMinute = (WORD)v[4]; st.wSecond = (WORD)v[5];
    if (v[0] < 1601 || v[0] > 9999 || v[1] > 12 || v[2] > 31 || v[3] > 23 || v[4] > 59 || v[5] > 59) return false;
    // Check the day of the month ourselves (including leap years) rather than
    // relying on SystemTimeToFileTime(), whose strictness varies between Windows versions.
    static const int daysIn[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    bool leap = (v[0] % 4 == 0 && v[0] % 100 != 0) || v[0] % 400 == 0;
    int maxDay = (v[1] == 2 && leap) ? 29 : daysIn[(v[1] >= 1 && v[1] <= 12) ? v[1] - 1 : 0];
    if (v[1] < 1 || v[2] < 1 || v[2] > maxDay) return false;
    FILETIME ft;
    if (!SystemTimeToFileTime(&st, &ft)) return false;
    *out = st;
    return true;
}

/**
 * @brief  Format a launch date/time as "YYYY-MM-DD HH:MM:SS".
 *
 * @param[in]  launch  The launch date/time (year..second are used).
 * @param[out] buf     Destination buffer, always NUL-terminated.
 * @param[in]  n       Size of @p buf in wide characters (at least 20).
 * Output: none (void).
 */
void FormatLaunchTime(const SYSTEMTIME& launch, wchar_t* buf, size_t n)
{
    _snwprintf(buf, n, L"%04d-%02d-%02d %02d:%02d:%02d", launch.wYear, launch.wMonth, launch.wDay,
               launch.wHour, launch.wMinute, launch.wSecond);
    buf[n - 1] = 0;
}

/**
 * @brief  Format a GMT (UTC) time of day, e.g. "14:05:09" or "2:05 PM".
 *
 * @param[in]  utc          The time to format (hour, minute and second are used).
 * @param[in]  use24h       true for 24-hour time; false for 12-hour with AM/PM.
 * @param[in]  showSeconds  true to include the seconds.
 * @param[out] buf          Destination buffer, always NUL-terminated.
 * @param[in]  n            Size of @p buf in wide characters.
 * Output: none (void).
 */
void FormatGmt(const SYSTEMTIME& utc, bool use24h, bool showSeconds, wchar_t* buf, size_t n)
{
    const SYSTEMTIME& st = utc;
    if (use24h) {
        if (showSeconds) _snwprintf(buf, n, L"%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
        else             _snwprintf(buf, n, L"%02d:%02d", st.wHour, st.wMinute);
    } else {
        int h = st.wHour % 12; if (h == 0) h = 12;
        const wchar_t* ap = st.wHour < 12 ? L"AM" : L"PM";
        if (showSeconds) _snwprintf(buf, n, L"%d:%02d:%02d %ls", h, st.wMinute, st.wSecond, ap);
        else             _snwprintf(buf, n, L"%d:%02d %ls", h, st.wMinute, ap);
    }
    buf[n - 1] = 0;
}

/**
 * @brief  Format the Mission Elapsed Time: the time since the launch.
 *
 * The text is "T+DDD:HH:MM:SS" after launch and "T-DDD:HH:MM:SS" (a countdown)
 * before it; DDD is the number of days (at least three digits).  When
 * @p showSeconds is false the seconds are omitted ("T+DDD:HH:MM"); a countdown
 * is then rounded up to the next minute so it reaches T-000:00:00 at launch.
 * Both times are GMT.
 *
 * @param[in]  now          The current time (from GetSystemTimeAsFileTime()).
 * @param[in]  launch       The launch date/time.
 * @param[in]  showSeconds  true to include the seconds.
 * @param[out] buf          Destination buffer, always NUL-terminated.
 * @param[in]  n            Size of @p buf in wide characters.
 * Output: none (void).
 */
void FormatMet(const FILETIME& now, const SYSTEMTIME& launch, bool showSeconds, wchar_t* buf, size_t n)
{
    FILETIME launchFt;
    if (!SystemTimeToFileTime(&launch, &launchFt)) { _snwprintf(buf, n, L"T+---:--:--:--"); buf[n - 1] = 0; return; }
    ULARGE_INTEGER a, b;
    a.LowPart = now.dwLowDateTime;      a.HighPart = now.dwHighDateTime;
    b.LowPart = launchFt.dwLowDateTime; b.HighPart = launchFt.dwHighDateTime;

    const ULONGLONG TICKS = 10000000ULL;                      // FILETIME ticks (100 ns) per second
    bool before = a.QuadPart < b.QuadPart;
    ULONGLONG diff = before ? b.QuadPart - a.QuadPart : a.QuadPart - b.QuadPart;
    ULONGLONG secs = before ? (diff + TICKS - 1) / TICKS      // countdown: round up so it reaches T-0 at launch
                            : diff / TICKS;
    if (!showSeconds) {
        if (before) secs = (secs + 59) / 60 * 60;
        _snwprintf(buf, n, L"T%lc%03llu:%02llu:%02llu", before ? L'-' : L'+',
                   secs / 86400, (secs / 3600) % 24, (secs / 60) % 60);
    } else {
        _snwprintf(buf, n, L"T%lc%03llu:%02llu:%02llu:%02llu", before ? L'-' : L'+',
                   secs / 86400, (secs / 3600) % 24, (secs / 60) % 60, secs % 60);
    }
    buf[n - 1] = 0;
}

/**
 * @brief  Format a number of seconds as M:SS, or H:MM:SS when an hour or more.
 *
 * @param[in] secs  Seconds remaining.
 * @return The formatted text.
 */
std::wstring FormatCountdown(ULONGLONG secs)
{
    wchar_t b[32];
    if (secs >= 3600) _snwprintf(b, 32, L"%llu:%02llu:%02llu", secs / 3600, (secs / 60) % 60, secs % 60);
    else              _snwprintf(b, 32, L"%llu:%02llu", secs / 60, secs % 60);
    b[31] = 0;
    return b;
}

/**
 * @file    platform.cpp
 * @brief   Implementation of the Windows-compatible time functions for non-Windows builds.
 * @ingroup mod_app
 *
 * This file compiles to nothing on Windows, where the real functions exist.
 */
#include "platform.h"

#ifndef _WIN32
/// @cond PLATFORM_SHIM
#include <time.h>

/// Seconds from 1601-01-01 (the FILETIME epoch) to 1970-01-01 (the Unix epoch).
static const long long EPOCH_DIFF_SECS = 11644473600LL;

/**
 * @brief  Number of days from 1970-01-01 to a calendar date (proleptic Gregorian calendar).
 *
 * @param[in] y  Year.
 * @param[in] m  Month, 1-12.
 * @param[in] d  Day of month, 1-31.
 * @return Days since 1970-01-01 (negative before it).
 */
static long long DaysFromCivil(long long y, unsigned m, unsigned d)
{
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long long)doe - 719468;
}

/**
 * @brief  Convert a day count since 1970-01-01 to a calendar date.
 *
 * @param[in]  z  Days since 1970-01-01.
 * @param[out] y  Year.
 * @param[out] m  Month, 1-12.
 * @param[out] d  Day of month.
 * Output: none (void).
 */
static void CivilFromDays(long long z, long long* y, unsigned* m, unsigned* d)
{
    z += 719468;
    long long era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long yy = (long long)yoe + era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = yy + (*m <= 2);
}

/** @return true if @p y is a leap year. */
static bool IsLeap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

/**
 * @brief  Convert a calendar date and time to a FILETIME (like the Windows function).
 *
 * @param[in]  st  The date and time; fields are range-checked (including the month length).
 * @param[out] ft  Receives the result.
 * @return true on success; false if a field is out of range or the year is before 1601.
 */
bool SystemTimeToFileTime(const SYSTEMTIME* st, FILETIME* ft)
{
    static const int mdays[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (st->wYear < 1601 || st->wMonth < 1 || st->wMonth > 12 || st->wDay < 1) return false;
    int dim = mdays[st->wMonth - 1] + (st->wMonth == 2 && IsLeap(st->wYear) ? 1 : 0);
    if (st->wDay > dim || st->wHour > 23 || st->wMinute > 59 || st->wSecond > 59 || st->wMilliseconds > 999)
        return false;
    long long days = DaysFromCivil(st->wYear, st->wMonth, st->wDay);
    long long secs = days * 86400LL + EPOCH_DIFF_SECS + st->wHour * 3600LL + st->wMinute * 60LL + st->wSecond;
    ULONGLONG t = (ULONGLONG)secs * 10000000ULL + (ULONGLONG)st->wMilliseconds * 10000ULL;
    ft->dwLowDateTime = (DWORD)(t & 0xFFFFFFFFu);
    ft->dwHighDateTime = (DWORD)(t >> 32);
    return true;
}

/**
 * @brief  Convert a FILETIME to a calendar date and time (like the Windows function).
 *
 * @param[in]  ft  The time.
 * @param[out] st  Receives the date and time (including the day of the week).
 * @return true on success.
 */
bool FileTimeToSystemTime(const FILETIME* ft, SYSTEMTIME* st)
{
    ULONGLONG t = ((ULONGLONG)ft->dwHighDateTime << 32) | ft->dwLowDateTime;
    long long secs = (long long)(t / 10000000ULL) - EPOCH_DIFF_SECS;
    st->wMilliseconds = (WORD)((t / 10000ULL) % 1000ULL);
    long long days = secs >= 0 ? secs / 86400 : -((-secs + 86399) / 86400);
    long long rem = secs - days * 86400;
    long long y; unsigned m, d;
    CivilFromDays(days, &y, &m, &d);
    st->wYear = (WORD)y; st->wMonth = (WORD)m; st->wDay = (WORD)d;
    st->wHour = (WORD)(rem / 3600); st->wMinute = (WORD)((rem / 60) % 60); st->wSecond = (WORD)(rem % 60);
    long long dow = (days + 4) % 7; if (dow < 0) dow += 7;     // 1970-01-01 was a Thursday
    st->wDayOfWeek = (WORD)dow;
    return true;
}

/**
 * @brief  Get the current UTC time as a FILETIME.
 *
 * @param[out] ft  Receives the time.
 * Output: none (void).
 */
void GetSystemTimeAsFileTime(FILETIME* ft)
{
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    ULONGLONG t = ((ULONGLONG)ts.tv_sec + EPOCH_DIFF_SECS) * 10000000ULL + (ULONGLONG)ts.tv_nsec / 100ULL;
    ft->dwLowDateTime = (DWORD)(t & 0xFFFFFFFFu);
    ft->dwHighDateTime = (DWORD)(t >> 32);
}

/**
 * @brief  Get the current UTC time as a calendar date and time.
 *
 * @param[out] st  Receives the time.
 * Output: none (void).
 */
void GetSystemTime(SYSTEMTIME* st)
{
    FILETIME ft; GetSystemTimeAsFileTime(&ft); FileTimeToSystemTime(&ft, st);
}

/**
 * @brief  Get the current local time (as the PC shows it) as a calendar date and time.
 *
 * @param[out] st  Receives the time.
 * Output: none (void).
 */
void GetLocalTime(SYSTEMTIME* st)
{
    struct timespec ts; clock_gettime(CLOCK_REALTIME, &ts);
    struct tm lt; time_t sec = ts.tv_sec; localtime_r(&sec, &lt);
    st->wYear = (WORD)(lt.tm_year + 1900); st->wMonth = (WORD)(lt.tm_mon + 1); st->wDay = (WORD)lt.tm_mday;
    st->wDayOfWeek = (WORD)lt.tm_wday;
    st->wHour = (WORD)lt.tm_hour; st->wMinute = (WORD)lt.tm_min; st->wSecond = (WORD)lt.tm_sec;
    st->wMilliseconds = (WORD)(ts.tv_nsec / 1000000);
}

/**
 * @brief  Get a millisecond tick count that only moves forward (like the Windows function).
 *
 * @return Milliseconds since an arbitrary start (the system boot).
 */
ULONGLONG GetTickCount64()
{
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (ULONGLONG)ts.tv_sec * 1000ULL + (ULONGLONG)ts.tv_nsec / 1000000ULL;
}
/// @endcond
#endif  // !_WIN32

/**
 * @file    platform.h
 * @brief   Platform layer for the portable core: Windows types on Windows, a small
 *          compatible subset of them elsewhere, plus the limits shared by every front end.
 * @ingroup mod_app
 *
 * The modules in core/ are written against the Windows types (SYSTEMTIME, FILETIME,
 * COLORREF, RECT, DWORD ...) and a handful of Windows functions.  On Windows this header
 * simply brings in the Windows headers.  On Linux it supplies equivalent definitions
 * (implemented in platform.cpp), so the same core source builds for both front ends.
 */
#pragma once

#ifdef _WIN32
#ifndef _WIN32_WINNT
/** Minimum Windows version targeted (0x0601 = Windows 7 API level). */
#define _WIN32_WINNT 0x0601
#endif
#ifndef WINVER
/** Windows version used by the SDK headers (0x0601 = Windows 7 API level). */
#define WINVER 0x0601
#endif
#ifndef UNICODE
/** Build the Win32 API calls in their wide-character (Unicode) form. */
#define UNICODE
#endif
#ifndef _UNICODE
/** Build the C runtime calls in their wide-character (Unicode) form. */
#define _UNICODE
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <iphlpapi.h>
#include <icmpapi.h>

#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <algorithm>
#include <string>
#include <vector>

#else   // ------------------------------------------------------------ non-Windows
/// @cond PLATFORM_SHIM   (Linux stand-ins for the Windows types and functions; not part of the documented API)
#include <stdint.h>
#include <string.h>
#include <wctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <wchar.h>
#include <algorithm>
#include <string>
#include <vector>

typedef unsigned char      BYTE;
typedef unsigned short     WORD;
typedef uint32_t           DWORD;
typedef unsigned int       UINT;
typedef long long          LONGLONG;
typedef unsigned long long ULONGLONG;
typedef uint32_t           COLORREF;   ///< 0x00BBGGRR, as on Windows.

#define RGB(r, g, b)    ((COLORREF)(((BYTE)(r)) | (((DWORD)(BYTE)(g)) << 8) | (((DWORD)(BYTE)(b)) << 16)))
#define GetRValue(c)    ((BYTE)((c) & 0xFF))
#define GetGValue(c)    ((BYTE)(((c) >> 8) & 0xFF))
#define GetBValue(c)    ((BYTE)(((c) >> 16) & 0xFF))

/** Maximum length of a font face name, including the terminator (as LF_FACESIZE on Windows). */
static const int LF_FACESIZE = 32;

/** A calendar date and time (same fields as the Windows structure). */
struct SYSTEMTIME { WORD wYear, wMonth, wDayOfWeek, wDay, wHour, wMinute, wSecond, wMilliseconds; };
/** A count of 100 ns intervals since 1601-01-01 (same layout as the Windows structure). */
struct FILETIME   { DWORD dwLowDateTime, dwHighDateTime; };
/** A 64-bit value viewed as two 32-bit halves. */
union ULARGE_INTEGER { struct { DWORD LowPart; DWORD HighPart; }; ULONGLONG QuadPart; };
/** A rectangle (same fields as the Windows structure). */
struct RECT { long left, top, right, bottom; };

bool      SystemTimeToFileTime(const SYSTEMTIME* st, FILETIME* ft);
bool      FileTimeToSystemTime(const FILETIME* ft, SYSTEMTIME* st);
void      GetSystemTimeAsFileTime(FILETIME* ft);
void      GetSystemTime(SYSTEMTIME* st);
void      GetLocalTime(SYSTEMTIME* st);
ULONGLONG GetTickCount64();

#define _snwprintf swprintf
#define _wcsicmp   wcscasecmp
#define _wcsnicmp  wcsncasecmp

/** @return @p a * @p b / @p c rounded to the nearest integer (like the Windows MulDiv; -1 if @p c is 0). */
inline int MulDiv(int a, int b, int c)
{
    if (c == 0) return -1;
    long long n = (long long)a * b, h = c > 0 ? c / 2 : -(c / 2);
    return (int)((n >= 0 ? n + h : n - h) / c);
}
/// @endcond
#endif  // _WIN32

/** Application name; used as the title of message boxes. */
static const wchar_t* const APP_NAME = L"PCDServerStatus";

/** Program version shown in the About box (keep in step with VERSION in the Makefile). */
static const wchar_t* const APP_VERSION = L"1.0";

/** Author shown in the About box. */
static const wchar_t* const APP_AUTHOR = L"Keith G. Chuvala";

/** Project home page shown in the About box. */
static const wchar_t* const APP_WEBSITE = L"https://github.com/kchuvala/PCDServerStatus";

/** Smallest permitted clock (GMT or MET) font height, in pixels. */
static const int   MIN_FONT      = 8;

/** Largest permitted clock (GMT or MET) font height, in pixels. */
static const int   MAX_FONT      = 2000;

/** Smallest permitted MET size, as a percentage of the GMT size. */
static const int   MIN_MET_PCT   = 10;

/** Largest permitted MET size, as a percentage of the GMT size. */
static const int   MAX_MET_PCT   = 300;

/** Smallest GMT adjustment, in seconds. */
static const int   MIN_GMT_ADJ   = -999;
/** Largest GMT adjustment, in seconds. */
static const int   MAX_GMT_ADJ   = 999;

/** Shortest permitted ping interval, in seconds. */
static const int   MIN_INTERVAL  = 1;

/** Longest permitted ping interval, in seconds (24 hours). */
static const int   MAX_INTERVAL  = 86400;

/** Size of the address buffer, in characters including the terminator (a DNS
 *  host name is at most 253 characters). */
static const int   ADDR_CHARS    = 256;

// ------------------------------------------------------------------ helpers
/**
 * @brief  Limit a value to an inclusive range.
 *
 * @tparam T   Any type supporting operator< and operator>.
 * @param[in] v    Value to limit.
 * @param[in] lo   Lowest permitted value.
 * @param[in] hi   Highest permitted value.
 * @return @p v if it lies within [@p lo, @p hi]; otherwise the nearest bound.
 */
template <class T> inline T Clamp(T v, T lo, T hi) { return v < lo ? lo : (v > hi ? hi : v); }


/** Base DPI: the 100% display scaling that all dimensions in the settings are written for. */
static const int BASE_DPI = 96;

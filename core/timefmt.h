/**
 * @file    timefmt.h
 * @brief   Time text: the GMT clock, the Mission Elapsed Time (MET), countdowns and the launch date/time.
 * @ingroup mod_timefmt
 *
 * Pure functions of their arguments (the current time is passed in), so they can be unit-tested
 * with fixed times.
 */
#pragma once
#include "platform.h"

bool ParseLaunchTime(const wchar_t* text, SYSTEMTIME* out);
void FormatLaunchTime(const SYSTEMTIME& launch, wchar_t* buf, size_t n);
void FormatGmt(const SYSTEMTIME& utc, bool use24h, bool showSeconds, wchar_t* buf, size_t n);
void FormatMet(const FILETIME& now, const SYSTEMTIME& launch, bool showSeconds, wchar_t* buf, size_t n);
std::wstring FormatCountdown(ULONGLONG secs);

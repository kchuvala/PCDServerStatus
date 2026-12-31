/**
 * @file    test_logic.cpp
 * @brief   Unit tests for the pure modules: address validation (address.cpp),
 *          time formatting (timefmt.cpp), command-line parsing (cmdline.cpp) and
 *          window placement geometry (placement.cpp).
 *
 * These modules take the current time as an argument and use no global state,
 * so the tests run with fixed times.  Build and run with @c make @c test.
 * The program prints one line per failed check and exits with status 0 only if
 * every check passed.
 */
#include "address.h"
#include "timefmt.h"
#include "cmdline.h"
#include "placement.h"
#include <vector>
#include <stdio.h>
#ifndef _WIN32
#include "settings.h"
#include "startup.h"
#include "textconv.h"
#include <unistd.h>
#include <fstream>
#include <sstream>
#endif

/** Number of checks run. */
static int g_checks = 0;

/** Number of checks that failed. */
static int g_failed = 0;

/** Record the outcome of one check; prints a line when it fails. */
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failed++; \
    wprintf(L"FAIL %hs:%d: %hs\n", __FILE__, __LINE__, #cond); } } while (0)

/** Check that a wide string equals the expected text. */
#define CHECK_STR(actual, expected) do { g_checks++; std::wstring a_ = (actual); \
    if (a_ != (expected)) { g_failed++; wprintf(L"FAIL %hs:%d: got \"%ls\", expected \"%ls\"\n", \
    __FILE__, __LINE__, a_.c_str(), (expected)); } } while (0)

/**
 * @brief  Build a SYSTEMTIME from calendar fields.
 * @param[in] y,mo,d  Year, month and day.
 * @param[in] h,mi,s  Hour, minute and second (default 0).
 * @return The SYSTEMTIME.
 */
static SYSTEMTIME ST(int y, int mo, int d, int h = 0, int mi = 0, int s = 0)
{
    SYSTEMTIME st = {};
    st.wYear = (WORD)y; st.wMonth = (WORD)mo; st.wDay = (WORD)d;
    st.wHour = (WORD)h; st.wMinute = (WORD)mi; st.wSecond = (WORD)s;
    return st;
}

/**
 * @brief  Convert a SYSTEMTIME to a FILETIME, adding a number of milliseconds.
 * @param[in] st     The time.
 * @param[in] addMs  Milliseconds to add (may be negative).
 * @return The FILETIME.
 */
static FILETIME FT(const SYSTEMTIME& st, long long addMs = 0)
{
    FILETIME ft; SystemTimeToFileTime(&st, &ft);
    ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    u.QuadPart += (ULONGLONG)(addMs * 10000LL);
    ft.dwLowDateTime = u.LowPart; ft.dwHighDateTime = u.HighPart;
    return ft;
}

/**
 * @brief  MET text for a launch time and "now" given as calendar fields plus milliseconds.
 * @param[in] launch       Launch time (GMT).
 * @param[in] now          Current time (GMT).
 * @param[in] nowAddMs     Milliseconds added to @p now.
 * @param[in] showSeconds  true to include seconds.
 * @return The MET text.
 */
static std::wstring Met(const SYSTEMTIME& launch, const SYSTEMTIME& now, long long nowAddMs, bool showSeconds)
{
    wchar_t b[64];
    FormatMet(FT(now, nowAddMs), launch, showSeconds, b, 64);
    return b;
}

/**
 * @brief  GMT text for a time of day.
 * @param[in] h,m,s        Hour, minute and second.
 * @param[in] use24h       true for 24-hour format.
 * @param[in] showSeconds  true to include seconds.
 * @return The GMT text.
 */
static std::wstring Gmt(int h, int m, int s, bool use24h, bool showSeconds)
{
    wchar_t b[64];
    FormatGmt(ST(2026, 1, 1, h, m, s), use24h, showSeconds, b, 64);
    return b;
}

/** Tests of ParseIPv4(), IsValidHostName() and ClassifyAddress(). */
static void TestAddress()
{
    BYTE ip[4] = {};
    CHECK(ParseIPv4(L"8.8.8.8", ip) && ip[0] == 8 && ip[3] == 8);
    CHECK(ParseIPv4(L"192.168.1.10", ip) && ip[0] == 192 && ip[1] == 168 && ip[2] == 1 && ip[3] == 10);
    CHECK(!ParseIPv4(L"999.1.1.1", ip));
    CHECK(!ParseIPv4(L"1.2.3", ip));
    CHECK(!ParseIPv4(L"1.2.3.4.5", ip));
    CHECK(!ParseIPv4(L"0.0.0.0", ip));
    CHECK(!ParseIPv4(L"", ip));

    CHECK(IsValidHostName(L"localhost"));
    CHECK(IsValidHostName(L"example.com"));
    CHECK(IsValidHostName(L"example.com."));
    CHECK(IsValidHostName(L"my-server"));
    CHECK(IsValidHostName(L"host_1.local"));
    CHECK(!IsValidHostName(L""));
    CHECK(!IsValidHostName(L"bad host!"));
    CHECK(!IsValidHostName(L"a..b"));
    CHECK(!IsValidHostName(L"-a.com"));
    CHECK(!IsValidHostName(L"a-.com"));
    CHECK(!IsValidHostName(L"256.256.256.256"));       // all-digit last label

    CHECK(ClassifyAddress(L"8.8.8.8", NULL) == ADDR_IPV4);
    CHECK(ClassifyAddress(L"example.com", NULL) == ADDR_HOSTNAME);
    CHECK(ClassifyAddress(L"999.1.1.1", NULL) == ADDR_INVALID);
    CHECK(ClassifyAddress(L"bad host!", NULL) == ADDR_INVALID);
    CHECK(ClassifyAddress(L"10.0.0.1", ip) == ADDR_IPV4 && ip[0] == 10 && ip[3] == 1);

    std::wstring longName(254, L'a');                     // too long for a DNS name
    CHECK(!IsValidHostName(longName.c_str()));
    std::wstring label64(64, L'a');                       // label longer than 63
    CHECK(!IsValidHostName((label64 + L".com").c_str()));

    CHECK_STR(AddrToText(0x0100007F), L"127.0.0.1");      // network byte order
}

/** Tests of ParseLaunchTime() and FormatLaunchTime(). */
static void TestLaunchTime()
{
    SYSTEMTIME st = {};
    CHECK(ParseLaunchTime(L"2026-03-14 09:26:53", &st) && st.wYear == 2026 && st.wMonth == 3 && st.wDay == 14 &&
          st.wHour == 9 && st.wMinute == 26 && st.wSecond == 53);
    CHECK(ParseLaunchTime(L"2026-03-14", &st) && st.wHour == 0 && st.wSecond == 0);
    CHECK(ParseLaunchTime(L"2026-03-14T09:26", &st) && st.wHour == 9 && st.wMinute == 26 && st.wSecond == 0);
    CHECK(ParseLaunchTime(L"2026-03-14 09:26:53 GMT", &st));
    CHECK(ParseLaunchTime(L"2024-02-29 00:00:00Z", &st));
    CHECK(ParseLaunchTime(L"2026-3-4 1:2:3", &st) && st.wMonth == 3 && st.wDay == 4 && st.wHour == 1);
    CHECK(!ParseLaunchTime(L"2026-02-30", &st));         // no such day
    CHECK(!ParseLaunchTime(L"2025-02-29", &st));         // not a leap year
    CHECK(!ParseLaunchTime(L"2026-13-01", &st));
    CHECK(!ParseLaunchTime(L"2026-03-14 25:00:00", &st));
    CHECK(!ParseLaunchTime(L"2026-03-14 09", &st));      // hour alone is not accepted
    CHECK(!ParseLaunchTime(L"2026-03-14 09:26:53 x", &st));
    CHECK(!ParseLaunchTime(L"abc", &st));
    CHECK(!ParseLaunchTime(L"", &st));

    wchar_t b[32];
    FormatLaunchTime(ST(2026, 1, 2, 3, 4, 5), b, 32);
    CHECK_STR(b, L"2026-01-02 03:04:05");
}

/** Tests of FormatGmt(). */
static void TestGmt()
{
    CHECK_STR(Gmt(14, 5, 9, true, true),   L"14:05:09");
    CHECK_STR(Gmt(14, 5, 9, true, false),  L"14:05");
    CHECK_STR(Gmt(14, 5, 9, false, true),  L"2:05:09 PM");
    CHECK_STR(Gmt(14, 5, 9, false, false), L"2:05 PM");
    CHECK_STR(Gmt(0, 0, 0, false, true),   L"12:00:00 AM");   // midnight
    CHECK_STR(Gmt(12, 0, 0, false, true),  L"12:00:00 PM");   // noon
    CHECK_STR(Gmt(0, 0, 0, true, true),    L"00:00:00");
    CHECK_STR(Gmt(23, 59, 59, true, true), L"23:59:59");
}

/** Tests of FormatMet() and FormatCountdown(). */
static void TestMet()
{
    SYSTEMTIME launch = ST(2026, 3, 14, 9, 0, 0);

    // after launch
    CHECK_STR(Met(launch, ST(2026, 3, 14, 9, 0, 0), 0, true),   L"T+000:00:00:00");
    CHECK_STR(Met(launch, ST(2026, 3, 14, 9, 0, 1), 0, true),   L"T+000:00:00:01");
    CHECK_STR(Met(launch, ST(2026, 3, 14, 9, 0, 0), 999, true), L"T+000:00:00:00");   // truncates
    CHECK_STR(Met(launch, ST(2026, 3, 15, 10, 2, 3), 0, true),  L"T+001:01:02:03");
    CHECK_STR(Met(launch, ST(2026, 3, 14, 9, 0, 59), 0, false), L"T+000:00:00");      // seconds hidden
    CHECK_STR(Met(launch, ST(2026, 3, 15, 10, 2, 3), 0, false), L"T+001:01:02");
    CHECK_STR(Met(launch, launch, 1000LL * 86400000LL, true), L"T+1000:00:00:00");     // > 999 days

    // before launch: a countdown, rounded up so it reaches T-0 at launch
    CHECK_STR(Met(launch, ST(2026, 3, 14, 8, 59, 59), 0, true),   L"T-000:00:00:01");
    CHECK_STR(Met(launch, ST(2026, 3, 14, 8, 59, 59), 500, true), L"T-000:00:00:01");  // 0.5 s left
    CHECK_STR(Met(launch, ST(2026, 3, 13, 9, 0, 0), 0, true),     L"T-001:00:00:00");
    CHECK_STR(Met(launch, ST(2026, 3, 14, 8, 59, 30), 0, false),  L"T-000:00:01");     // rounds up to the minute
    CHECK_STR(Met(launch, ST(2026, 3, 14, 8, 59, 0), 0, false),   L"T-000:00:01");
    CHECK_STR(Met(launch, ST(2026, 3, 14, 8, 58, 59), 0, false),  L"T-000:00:02");

    // an invalid launch time is shown as dashes
    wchar_t b[64];
    FormatMet(FT(ST(2026, 1, 1)), ST(2026, 2, 30), true, b, 64);
    CHECK_STR(b, L"T+---:--:--:--");

    CHECK_STR(FormatCountdown(0), L"0:00");
    CHECK_STR(FormatCountdown(59), L"0:59");
    CHECK_STR(FormatCountdown(60), L"1:00");
    CHECK_STR(FormatCountdown(3599), L"59:59");
    CHECK_STR(FormatCountdown(3600), L"1:00:00");
    CHECK_STR(FormatCountdown(86399), L"23:59:59");
}

/**
 * @brief  Run the command-line parser on a list of arguments.
 * @param[in]     args  The arguments (without the program name).
 * @param[in,out] s     Settings to change.
 * @param[out]    o     Start-up options (initialized here).
 * @param[out]    err   Error text.
 * @return true if the command line was valid.
 */
static bool Cmd(std::vector<std::wstring> args, Settings& s, CmdOptions& o, std::wstring& err)
{
    std::vector<wchar_t*> v;
    for (auto& a : args) v.push_back(&a[0]);
    o = CmdOptions();
    o.help = o.useDefaults = o.hasConfig = o.save = o.saveOnly = false;
    return ParseCommandLine((int)v.size(), v.data(), s, o, err);
}

/** Tests of the command-line parser. */
static void TestCmdLine()
{
    Settings s = {}; CmdOptions o; std::wstring e;
    wcscpy(s.fontName, L"Arial"); s.fontSize = 100; s.metScale = 100; s.intervalSec = 30;
    s.showSeconds = true; s.showPanel = true; s.winDpi = 96;

    CHECK(Cmd({}, s, o, e) && e.empty() && !o.hasConfig && !o.save);

    CHECK(Cmd({L"--font", L"Consolas", L"--size", L"150", L"--met-size=60", L"--gmt-adjust", L"-37"}, s, o, e));
    CHECK(wcscmp(s.fontName, L"Consolas") == 0 && s.fontSize == 150 && s.metScale == 60 && s.gmtAdjust == -37);

    // on/off options: bare flag = on, optional value, "=value", and /-prefix (Windows only).
    s.showSeconds = false; s.showPanel = true;
#ifdef _WIN32
    CHECK(Cmd({L"--seconds", L"--panel", L"off", L"/auto-fit=yes", L"--ping"}, s, o, e));
#else
    CHECK(Cmd({L"--seconds", L"--panel", L"off", L"--auto-fit=yes", L"--ping"}, s, o, e));
    CHECK(!Cmd({L"/etc/a.ini", L"/etc/b.ini"}, s, o, e));       // on Linux /... is a settings file path, not an option
#endif
    CHECK(s.showSeconds && !s.showPanel && s.autoFit && s.pingEnabled);
    s.useLocal = false;
    CHECK(Cmd({L"--local-time"}, s, o, e) && s.useLocal);
    CHECK(Cmd({L"--local-time=off"}, s, o, e) && !s.useLocal);
    CHECK(Cmd({L"--SECONDS=0", L"--met", L"--size", L"90"}, s, o, e));       // "--met" followed by an option
    CHECK(!s.showSeconds && s.showMet && s.fontSize == 90);

    // hours, colors, launch time, address
    CHECK(Cmd({L"--hours", L"24", L"--text-color", L"#FF8000", L"--bg-color=102030", L"--colon-color", L"0xAABBCC"}, s, o, e));
    CHECK(s.use24h && s.textColor == RGB(255, 128, 0) && s.bgColor == RGB(0x10, 0x20, 0x30) && s.sepColor == RGB(0xAA, 0xBB, 0xCC));
    CHECK(Cmd({L"--launch", L"2027-03-14 09:30:00", L"--address", L"example.org", L"--interval", L"5"}, s, o, e));
    CHECK(s.launch.wYear == 2027 && s.launch.wMonth == 3 && s.launch.wDay == 14 && s.launch.wHour == 9 && s.launch.wMinute == 30);
    CHECK(wcscmp(s.address, L"example.org") == 0 && s.intervalSec == 5);

    // later options override earlier ones
    CHECK(Cmd({L"--size", L"120", L"--size", L"130"}, s, o, e) && s.fontSize == 130);

    // start-up options and the settings file
    CHECK(Cmd({L"--config", L"mission.ini", L"--save"}, s, o, e) && o.hasConfig && o.configFile == L"mission.ini" && o.save && !o.saveOnly);
    CHECK(Cmd({L"mission2.ini", L"--save-only", L"--defaults"}, s, o, e) && o.configFile == L"mission2.ini" && o.saveOnly && o.useDefaults);
    CHECK(Cmd({L"-c", L"a.ini"}, s, o, e) && o.configFile == L"a.ini");
    CHECK(Cmd({L"--help"}, s, o, e) && o.help);
    CHECK(Cmd({L"-?"}, s, o, e) && o.help);

    // window geometry: sizes are stored in 96-DPI units
    s.winW = 1500; s.winH = 900; s.winDpi = 144;
    CHECK(Cmd({L"--width", L"800"}, s, o, e) && s.winW == 800 && s.winH == 600 && s.winDpi == 96);
    Settings s2 = {}; s2.winDpi = 96;
    CHECK(Cmd({L"--height", L"500", L"--x", L"-20", L"--y", L"40", L"--maximized"}, s2, o, e));
    CHECK(s2.winH == 500 && s2.winW == 1240 && s2.winX == -20 && s2.winY == 40 && s2.maximized);

    // errors: each problem is reported, and bad values change nothing
    s.fontSize = 100; s.intervalSec = 30;
    CHECK(!Cmd({L"--size", L"7"}, s, o, e) && !e.empty() && s.fontSize == 100);
    CHECK(!Cmd({L"--size", L"abc"}, s, o, e));
    CHECK(!Cmd({L"--met-size", L"301"}, s, o, e));
    CHECK(!Cmd({L"--gmt-adjust", L"1000"}, s, o, e));
    CHECK(!Cmd({L"--interval", L"0"}, s, o, e) && s.intervalSec == 30);
    CHECK(!Cmd({L"--hours", L"13"}, s, o, e));
    CHECK(!Cmd({L"--text-color", L"red"}, s, o, e));
    CHECK(!Cmd({L"--launch", L"2025-02-30 00:00:00"}, s, o, e));
    CHECK(!Cmd({L"--address", L"bad host!"}, s, o, e));
    CHECK(!Cmd({L"--bogus"}, s, o, e));
    CHECK(!Cmd({L"--size"}, s, o, e));
    CHECK(!Cmd({L"--save=yes"}, s, o, e));
    CHECK(!Cmd({L"--panel=maybe"}, s, o, e));
    CHECK(!Cmd({L"a.ini", L"b.ini"}, s, o, e));
    // off-screen check option
    CHECK(Cmd({L"--center-offscreen", L"off"}, s, o, e) && !s.centerOffscreen);
    CHECK(Cmd({L"--center-offscreen"}, s, o, e) && s.centerOffscreen);
    CHECK(!Cmd({L"--center-offscreen=maybe"}, s, o, e));
    CHECK(CommandLineUsage().find(L"--center-offscreen") != std::wstring::npos);
    // full-screen start-up option
    CHECK(Cmd({L"--fullscreen"}, s, o, e) && s.startFullscreen);
    CHECK(Cmd({L"--fullscreen", L"off"}, s, o, e) && !s.startFullscreen);
    CHECK(Cmd({L"--fullscreen=on"}, s, o, e) && s.startFullscreen);
    CHECK(!Cmd({L"--fullscreen=sometimes"}, s, o, e));
    CHECK(CommandLineUsage().find(L"--fullscreen") != std::wstring::npos);

    CHECK(!Cmd({L"--size", L"x", L"--bogus"}, s, o, e) && e.find(L"--size") != std::wstring::npos && e.find(L"--bogus") != std::wstring::npos);

    // the usage text mentions every kind of option
    std::wstring u = CommandLineUsage();
    CHECK(u.find(L"--panel") != std::wstring::npos && u.find(L"--save-only") != std::wstring::npos && u.find(L"--config") != std::wstring::npos);
}

/**
 * @brief  Tests for window placement: reachability and centering.
 */
static void TestPlacement()
{
    RECT m1 = { 0, 0, 1920, 1040 };             // primary work area
    RECT m2 = { 1920, 0, 3840, 1040 };          // monitor to the right
    RECT m3 = { -1280, 100, 0, 900 };           // smaller monitor to the left, offset down
    RECT both[2] = { m1, m2 };
    RECT three[3] = { m1, m2, m3 };

    RECT inside = { 100, 100, 1340, 800 };
    CHECK(IsWindowReachable(inside, &m1, 1, 32, 100));
    RECT away = { 5000, 100, 6240, 800 };
    CHECK(!IsWindowReachable(away, both, 2, 32, 100));
    RECT below = { 100, 1500, 1340, 2200 };
    CHECK(!IsWindowReachable(below, both, 2, 32, 100));
    RECT above = { 100, -800, 1340, -100 };
    CHECK(!IsWindowReachable(above, both, 2, 32, 100));
    RECT bottomOnly = { 100, -600, 1340, 40 };  // title bar off the top; only the bottom shows
    CHECK(!IsWindowReachable(bottomOnly, both, 2, 32, 100));
    RECT titleEdge = { 100, -8, 1340, 700 };    // title bar mostly visible
    CHECK(IsWindowReachable(titleEdge, both, 2, 32, 100));
    RECT sliver = { 1900, 100, 3000 + 1000, 800 };  // spans the seam between two monitors
    CHECK(IsWindowReachable(sliver, both, 2, 32, 100));
    RECT edge = { -1230, 100, 10, 800 };        // only 10 px visible on the right of m1... and part of m3
    CHECK(IsWindowReachable(edge, three, 3, 32, 100));       // m3 shows most of its title bar
    CHECK(!IsWindowReachable(edge, both, 2, 32, 100));       // without m3 only 10 px show
    RECT onSecond = { 2500, 200, 3700, 900 };
    CHECK(IsWindowReachable(onSecond, both, 2, 32, 100));
    CHECK(!IsWindowReachable(onSecond, &m1, 1, 32, 100));    // second monitor unplugged
    RECT empty = { 10, 10, 10, 50 };
    CHECK(!IsWindowReachable(empty, both, 2, 32, 100));
    RECT narrow = { 100, 100, 150, 800 };       // narrower than minW: judged by its own width
    CHECK(IsWindowReachable(narrow, both, 2, 32, 100));
    CHECK(!IsWindowReachable(inside, both, 0, 32, 100));     // no monitors at all

    RECT c = CenterInArea(1240, 700, m1);
    CHECK(c.left == 340 && c.top == 170 && c.right == 1580 && c.bottom == 870);
    c = CenterInArea(1240, 700, m2);
    CHECK(c.left == 1920 + 340 && c.top == 170 && c.right - c.left == 1240 && c.bottom - c.top == 700);
    c = CenterInArea(1240, 700, m3);                         // negative coordinates
    CHECK(c.left == -1260 && c.right == -20 && c.top == 150 && c.bottom == 850);
    c = CenterInArea(1500, 700, m3);                         // wider than the area: shrunk to the width
    CHECK(c.left == -1280 && c.right == 0 && c.top == 150 && c.bottom == 850);
    // nearest area: most overlap wins; otherwise the closest one
    CHECK(NearestAreaIndex(inside, both, 2) == 0);
    CHECK(NearestAreaIndex(onSecond, both, 2) == 1);
    RECT straddle = { 1500, 100, 3000, 800 };                // more of it on the second monitor
    CHECK(NearestAreaIndex(straddle, both, 2) == 1);
    CHECK(NearestAreaIndex(away, both, 2) == 1);             // far to the right: nearest is the right-hand monitor
    CHECK(NearestAreaIndex(below, both, 2) == 0);            // below the left-hand part of the screen
    RECT farLeft = { -9000, 300, -7800, 900 };
    CHECK(NearestAreaIndex(farLeft, three, 3) == 2);         // nearest to the monitor on the left
    CHECK(NearestAreaIndex(inside, both, 0) == -1);
    c = CenterInArea(3000, 2000, m1);                        // larger than the area: shrunk to fit
    CHECK(c.left == 0 && c.top == 0 && c.right == 1920 && c.bottom == 1040);
}

/**
 * @brief  Run every test and report the result.
 * @return 0 if every check passed, 1 otherwise.
 */
#ifndef _WIN32
/**
 * @brief  Read a whole file.
 * @param[in] path  File to read.
 * @return The contents (empty if it cannot be opened).
 */
static std::string Slurp(const std::string& path)
{
    std::ifstream f(path, std::ios::binary);
    std::stringstream ss; ss << f.rdbuf();
    return ss.str();
}

/**
 * @brief  Full-path helper for BuildStartupSettings(): the tests only use absolute names.
 * @param[in] n  File name.
 * @return @p n unchanged.
 */
static std::wstring TestFullPath(const std::wstring& n) { return n; }

/** Linux-only checks: the UTF-8 conversion, the time shims, the INI file and the start-up logic. */
static void TestLinuxPlatform()
{
    // UTF-8 conversion round trip (with a non-ASCII character).
    std::wstring w = L"Caf\u00e9 \u20ac";
    CHECK(Utf8ToWide(WideToUtf8(w)) == w);
    CHECK(WideToUtf8(L"A") == "A");
    CHECK(Utf8ToWide(std::string("\xff", 1)) == L"\ufffd");

    // Time shims against known values: 2000-03-01 12:34:56 UTC.
    SYSTEMTIME st = ST(2000, 3, 1, 12, 34, 56);
    FILETIME ft; CHECK(SystemTimeToFileTime(&st, &ft));
    ULARGE_INTEGER u; u.LowPart = ft.dwLowDateTime; u.HighPart = ft.dwHighDateTime;
    CHECK(u.QuadPart == 125963876960000000ULL);
    SYSTEMTIME back; CHECK(FileTimeToSystemTime(&ft, &back));
    CHECK(back.wYear == 2000 && back.wMonth == 3 && back.wDay == 1 && back.wHour == 12 && back.wMinute == 34 && back.wSecond == 56);
    CHECK(back.wDayOfWeek == 3);                                  // a Wednesday
    SYSTEMTIME bad = ST(2001, 2, 29); CHECK(!SystemTimeToFileTime(&bad, &ft));   // not a leap year

    // INI file: case-insensitive reads, writes preserve unrelated content.
    char tmpl[] = "/tmp/pss_testXXXXXX";
    char* dir = mkdtemp(tmpl);
    CHECK(dir != NULL);
    if (!dir) return;
    std::string ini = std::string(dir) + "/t.ini";
    g_iniPath = Utf8ToWide(ini);
    CHECK(!IniFileExists());
    CHECK(IniWriteString(L"Clock", L"FontName", L"Caf\u00e9 Mono"));
    CHECK(IniFileExists());
    CHECK_STR(IniReadString(L"clock", L"FONTNAME", L"x"), L"Caf\u00e9 Mono");
    CHECK_STR(IniReadString(L"Clock", L"Missing", L"dflt"), L"dflt");
    { std::ofstream f(ini, std::ios::app); f << "\n[Other]\n; a comment\nKeep=this\n"; }
    CHECK(IniWriteString(L"Clock", L"FontName", L"Plain"));
    CHECK(IniWriteString(L"Clock", L"FontSize", L"123"));
    CHECK_STR(IniReadString(L"Clock", L"FontName", L""), L"Plain");
    CHECK_STR(IniReadString(L"Other", L"Keep", L""), L"this");
    CHECK(Slurp(ini).find("; a comment") != std::string::npos);

    // Settings round trip through the file.
    Settings keep = g;
    g.fontSize = 222; g.metScale = 150; g.startFullscreen = true; g.centerOffscreen = false; g.showSeconds = false;
    CHECK(SaveSettings());
    g.fontSize = 100; g.metScale = 100; g.startFullscreen = false; g.centerOffscreen = true; g.showSeconds = true;
    CHECK(LoadSettings());
    CHECK(g.fontSize == 222 && g.metScale == 150 && g.startFullscreen && !g.centerOffscreen && !g.showSeconds);
    g = keep;

    // Start-up: --save-only writes the file and exits; a missing --config file is exit code 2.
    std::string ini2 = std::string(dir) + "/s.ini";
    std::vector<std::wstring> a = { L"--defaults", L"--size", L"150", L"--fullscreen", L"--save-only", Utf8ToWide(ini2) };
    std::vector<wchar_t*> p; for (auto& x : a) p.push_back(&x[0]);
    CmdOptions o; std::wstring msg; bool err = false, quit = false;
    int rc = BuildStartupSettings((int)p.size(), p.data(), TestFullPath, o, msg, err, quit);
    CHECK(rc == 0 && quit);
    std::string txt = Slurp(ini2);
    CHECK(txt.find("FontSize=150") != std::string::npos && txt.find("StartFullScreen=1") != std::string::npos);

    std::vector<std::wstring> b = { L"--config", Utf8ToWide(std::string(dir) + "/nope.ini") };
    std::vector<wchar_t*> q; for (auto& x : b) q.push_back(&x[0]);
    msg.clear(); err = quit = false;
    rc = BuildStartupSettings((int)q.size(), q.data(), TestFullPath, o, msg, err, quit);
    CHECK(rc == 2 && quit && err && !msg.empty());

    unlink(ini.c_str()); unlink(ini2.c_str()); rmdir(dir);
}
#endif

/**
 * @brief  Run every test.
 * @return 0 if every check passed, otherwise 1.
 */
int main()
{
    TestAddress();
    TestLaunchTime();
    TestGmt();
    TestMet();
    TestCmdLine();
    TestPlacement();
#ifndef _WIN32
    TestLinuxPlatform();
#endif
    wprintf(L"%d checks, %d failed\n", g_checks, g_failed);
    return g_failed == 0 ? 0 : 1;
}

/**
 * @file    cmdline.cpp
 * @brief   Command-line option parsing for PCDServerStatus.
 * @ingroup mod_cmdline
 *
 * Every setting has a long option (`--name value` or `--name=value`).  Options
 * that switch something on or off take an optional on/off value: `--seconds`
 * means on, `--seconds off` or `--seconds=off` means off.  A bare argument that
 * is not an option names the settings file.  Both `--name` and `/name` are
 * accepted, and names are not case sensitive.
 */
#include "cmdline.h"
#include <cwctype>
#include "address.h"
#include "timefmt.h"

/** What kind of value an option takes. */
enum OptKind {
    K_FLAG,     ///< No value.
    K_BOOL,     ///< Optional on/off value (default on).
    K_VALUE     ///< Required value.
};

/** Identifies each option. */
enum OptId {
    O_HELP, O_CONFIG, O_DEFAULTS, O_SAVE, O_SAVEONLY,
    O_FONT, O_SIZE, O_AUTOFIT, O_SECONDS, O_LOCAL, O_HOURS, O_TEXTCOLOR, O_COLONCOLOR, O_BGCOLOR,
    O_MET, O_LAUNCH, O_METSIZE, O_GMTADJ,
    O_PING, O_ADDRESS, O_INTERVAL, O_ONCOLOR, O_OFFCOLOR,
    O_PANEL, O_FULLSCREEN, O_SAVEONEXIT, O_CENTER, O_MAXIMIZED, O_X, O_Y, O_WIDTH, O_HEIGHT
};

/** One row of the option table. */
struct OptDef {
    OptId          id;      ///< Option identifier.
    const wchar_t* name;    ///< Long name, lower case, without the leading dashes.
    const wchar_t* alias;   ///< Optional one-letter alias (NULL if none).
    OptKind        kind;    ///< Kind of value.
    const wchar_t* arg;     ///< Placeholder shown in the usage text.
    const wchar_t* help;    ///< One-line description for the usage text (NULL: starts a section when group is set).
    const wchar_t* group;   ///< If not NULL, a section heading printed before this option.
};

/** The option table; also the source of the usage text. */
static const OptDef OPTS[] = {
    { O_HELP,      L"help",          L"h", K_FLAG,  L"",            L"Show this list and exit", L"General" },
    { O_CONFIG,    L"config",        L"c", K_VALUE, L"FILE",        L"Load settings from FILE instead of the default file (a bare FILE name does the same)", NULL },
    { O_DEFAULTS,  L"defaults",      NULL, K_FLAG,  L"",            L"Ignore any existing settings file; start from the built-in defaults", NULL },
    { O_SAVE,      L"save",          NULL, K_FLAG,  L"",            L"Write the resulting settings to the settings file, then run", NULL },
    { O_SAVEONLY,  L"save-only",     NULL, K_FLAG,  L"",            L"Write the settings file and exit without opening a window", NULL },

    { O_FONT,      L"font",          NULL, K_VALUE, L"NAME",        L"Font for the time display", L"Clock" },
    { O_SIZE,      L"size",          NULL, K_VALUE, L"PIXELS",      L"GMT font size, 96-DPI pixels (8-2000)", NULL },
    { O_AUTOFIT,   L"auto-fit",      NULL, K_BOOL,  L"[on|off]",    L"Fit the text to the window", NULL },
    { O_SECONDS,   L"seconds",       NULL, K_BOOL,  L"[on|off]",    L"Show seconds (GMT and MET)", NULL },
    { O_LOCAL,     L"local-time",    NULL, K_BOOL,  L"[on|off]",    L"Show the local system time instead of GMT", NULL },
    { O_HOURS,     L"hours",         NULL, K_VALUE, L"12|24",       L"12-hour (AM/PM) or 24-hour GMT time", NULL },
    { O_TEXTCOLOR, L"text-color",    NULL, K_VALUE, L"RRGGBB",      L"Text color (hex, with or without #)", NULL },
    { O_COLONCOLOR,L"colon-color",   NULL, K_VALUE, L"RRGGBB",      L"Color of the colons and the T+ prefix", NULL },
    { O_BGCOLOR,   L"bg-color",      NULL, K_VALUE, L"RRGGBB",      L"Normal window background color", NULL },

    { O_MET,       L"met",           NULL, K_BOOL,  L"[on|off]",    L"Show the Mission Elapsed Time", L"Mission Elapsed Time" },
    { O_LAUNCH,    L"launch",        NULL, K_VALUE, L"\"YYYY-MM-DD HH:MM:SS\"", L"Launch date and time, GMT", NULL },
    { O_METSIZE,   L"met-size",      NULL, K_VALUE, L"PERCENT",     L"MET size as a percentage of the GMT size (10-300)", NULL },
    { O_GMTADJ,    L"gmt-adjust",    NULL, K_VALUE, L"SECONDS",     L"Seconds added to the real GMT, negative to subtract (-999..999)", NULL },

    { O_PING,      L"ping",          NULL, K_BOOL,  L"[on|off]",    L"Enable ping monitoring", L"Ping" },
    { O_ADDRESS,   L"address",       NULL, K_VALUE, L"HOST",        L"IPv4 address or host name to ping", NULL },
    { O_INTERVAL,  L"interval",      NULL, K_VALUE, L"SECONDS",     L"Seconds between pings (1-86400)", NULL },
    { O_ONCOLOR,   L"online-color",  NULL, K_VALUE, L"RRGGBB",      L"Window background when the ping succeeds", NULL },
    { O_OFFCOLOR,  L"offline-color", NULL, K_VALUE, L"RRGGBB",      L"Window background when the ping fails", NULL },

    { O_PANEL,     L"panel",         NULL, K_BOOL,  L"[on|off]",    L"Show the settings window (control panel) at start-up", L"Application" },
    { O_FULLSCREEN,L"fullscreen",    NULL, K_BOOL,  L"[on|off]",    L"Start in full-screen mode (no title bar, menu or settings window)", NULL },
    { O_SAVEONEXIT,L"save-on-exit",  NULL, K_BOOL,  L"[on|off]",    L"Save the settings automatically when the program exits", NULL },
    { O_CENTER,    L"center-offscreen", NULL, K_BOOL, L"[on|off]", L"At start-up, move an off-screen window to the center of the nearest monitor (default on)", NULL },
    { O_MAXIMIZED, L"maximized",     NULL, K_BOOL,  L"[on|off]",    L"Start with the window maximized", NULL },
    { O_X,         L"x",             NULL, K_VALUE, L"PIXELS",      L"Window left edge, screen coordinates", NULL },
    { O_Y,         L"y",             NULL, K_VALUE, L"PIXELS",      L"Window top edge, screen coordinates", NULL },
    { O_WIDTH,     L"width",         NULL, K_VALUE, L"PIXELS",      L"Window width, 96-DPI pixels (scaled on high-DPI displays)", NULL },
    { O_HEIGHT,    L"height",        NULL, K_VALUE, L"PIXELS",      L"Window height, 96-DPI pixels (scaled on high-DPI displays)", NULL },
};

/** Number of rows in OPTS. */
static const int OPT_COUNT = (int)(sizeof(OPTS) / sizeof(OPTS[0]));

/**
 * @brief  Convert a string to lower case.
 * @param[in] s  The text.
 * @return A lower-case copy.
 */
static std::wstring Lower(std::wstring s)
{
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

/**
 * @brief  Recognize an on/off word.
 * @param[in]  text  The word (on, off, true, false, yes, no, 1, 0; any case).
 * @param[out] val   Receives the value when the word is recognized.
 * @return true if @p text is an on/off word.
 */
static bool ParseBoolWord(const std::wstring& text, bool* val)
{
    std::wstring t = Lower(text);
    if (t == L"on" || t == L"true" || t == L"yes" || t == L"1")  { *val = true;  return true; }
    if (t == L"off" || t == L"false" || t == L"no" || t == L"0") { *val = false; return true; }
    return false;
}

/**
 * @brief  Parse a whole-number option value and check its range.
 * @param[in]  text  The text.
 * @param[in]  lo    Smallest allowed value.
 * @param[in]  hi    Largest allowed value.
 * @param[out] val   Receives the value on success.
 * @return true if @p text is a whole number from @p lo to @p hi.
 */
static bool ParseIntRange(const std::wstring& text, int lo, int hi, int* val)
{
    if (text.empty()) return false;
    wchar_t* e = NULL;
    long v = wcstol(text.c_str(), &e, 10);
    if (*e != 0 || v < lo || v > hi) return false;
    *val = (int)v;
    return true;
}

/**
 * @brief  Parse a color written as RRGGBB, \#RRGGBB or 0xRRGGBB.
 * @param[in]  text  The text.
 * @param[out] c     Receives the color on success.
 * @return true if @p text is a valid hex color.
 */
static bool ParseColor(const std::wstring& text, COLORREF* c)
{
    std::wstring t = text;
    if (!t.empty() && t[0] == L'#') t = t.substr(1);
    else if (t.size() > 2 && t[0] == L'0' && (t[1] == L'x' || t[1] == L'X')) t = t.substr(2);
    if (t.size() != 6) return false;
    for (wchar_t ch : t) if (!iswxdigit(ch)) return false;
    unsigned long v = wcstoul(t.c_str(), NULL, 16);
    *c = RGB((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF);
    return true;
}

/**
 * @brief  Switch the saved window size to 96-DPI units, so that a size given on
 *         the command line combines correctly with one loaded from the file.
 * @param[in,out] s  The settings.
 * Output: none (void).
 */
static void WindowTo96Dpi(Settings& s)
{
    if (s.winDpi > 0 && s.winDpi != BASE_DPI) {
        if (s.winW > 0) s.winW = MulDiv(s.winW, BASE_DPI, s.winDpi);
        if (s.winH > 0) s.winH = MulDiv(s.winH, BASE_DPI, s.winDpi);
    }
    s.winDpi = BASE_DPI;
}

/**
 * @brief  Apply one option to the settings (or to the start-up options).
 *
 * @param[in]     d       The option.
 * @param[in]     shown   The option as typed, for error messages.
 * @param[in]     value   The option's value ("" for flags).
 * @param[in]     on      The on/off value of a K_BOOL option.
 * @param[in,out] s       Settings to change.
 * @param[in,out] o       Start-up options to change.
 * @param[in,out] errors  Receives one line per problem.
 * Output: none (void).
 */
static void ApplyOption(const OptDef& d, const std::wstring& shown, const std::wstring& value, bool on,
                        Settings& s, CmdOptions& o, std::wstring& errors)
{
    int n = 0; COLORREF c = 0;
    auto bad = [&](const std::wstring& why) { errors += L"  " + shown + L": " + why + L"\n"; };
    auto num = [&](int lo, int hi) {
        if (ParseIntRange(value, lo, hi, &n)) return true;
        bad(L"'" + value + L"' is not a whole number from " + std::to_wstring(lo) + L" to " + std::to_wstring(hi));
        return false;
    };
    auto col = [&]() {
        if (ParseColor(value, &c)) return true;
        bad(L"'" + value + L"' is not a color; use six hex digits such as 1E90FF");
        return false;
    };

    switch (d.id) {
    case O_HELP:      o.help = true; break;
    case O_CONFIG:
        if (o.hasConfig && o.configFile != value) bad(L"a second settings file was given");
        else { o.hasConfig = true; o.configFile = value; }
        break;
    case O_DEFAULTS:  o.useDefaults = true; break;
    case O_SAVE:      o.save = true; break;
    case O_SAVEONLY:  o.saveOnly = true; break;

    case O_FONT:
        if (value.empty() || value.size() >= LF_FACESIZE) bad(L"the font name must be 1 to 31 characters");
        else wcscpy(s.fontName, value.c_str());
        break;
    case O_SIZE:      if (num(MIN_FONT, MAX_FONT)) s.fontSize = n; break;
    case O_AUTOFIT:   s.autoFit = on; break;
    case O_SECONDS:   s.showSeconds = on; break;
    case O_LOCAL:     s.useLocal = on; break;
    case O_HOURS:
        if (value == L"12") s.use24h = false;
        else if (value == L"24") s.use24h = true;
        else bad(L"'" + value + L"' is not 12 or 24");
        break;
    case O_TEXTCOLOR:  if (col()) s.textColor = c; break;
    case O_COLONCOLOR: if (col()) s.sepColor  = c; break;
    case O_BGCOLOR:    if (col()) s.bgColor   = c; break;

    case O_MET:       s.showMet = on; break;
    case O_LAUNCH: {
        SYSTEMTIME st;
        if (ParseLaunchTime(value.c_str(), &st)) s.launch = st;
        else bad(L"'" + value + L"' is not a valid date and time; use \"YYYY-MM-DD HH:MM:SS\"");
        break;
    }
    case O_METSIZE:   if (num(MIN_MET_PCT, MAX_MET_PCT)) s.metScale = n; break;
    case O_GMTADJ:    if (num(MIN_GMT_ADJ, MAX_GMT_ADJ)) s.gmtAdjust = n; break;

    case O_PING:      s.pingEnabled = on; break;
    case O_ADDRESS:
        if (value.size() >= ADDR_CHARS || ClassifyAddress(value.c_str(), NULL) == ADDR_INVALID)
            bad(L"'" + value + L"' is not an IPv4 address or a valid host name");
        else wcscpy(s.address, value.c_str());
        break;
    case O_INTERVAL:  if (num(MIN_INTERVAL, MAX_INTERVAL)) s.intervalSec = n; break;
    case O_ONCOLOR:   if (col()) s.onColor  = c; break;
    case O_OFFCOLOR:  if (col()) s.offColor = c; break;

    case O_PANEL:     s.showPanel = on; break;
    case O_FULLSCREEN:s.startFullscreen = on; break;
    case O_SAVEONEXIT:s.saveOnExit = on; break;
    case O_CENTER:    s.centerOffscreen = on; break;
    case O_MAXIMIZED: s.maximized = on; break;
    case O_X:         if (num(-32000, 32000)) s.winX = n; break;
    case O_Y:         if (num(-32000, 32000)) s.winY = n; break;
    case O_WIDTH:
        if (num(200, 32000)) {
            WindowTo96Dpi(s);
            s.winW = n;
            if (s.winH <= 0) s.winH = 700;      // default height when only the width is given
        }
        break;
    case O_HEIGHT:
        if (num(150, 32000)) {
            WindowTo96Dpi(s);
            s.winH = n;
            if (s.winW <= 0) s.winW = 1240;     // default width when only the height is given
        }
        break;
    }
}

/**
 * @brief  Parse the command-line arguments (without the program name).
 *
 * Options are applied to @p s in the order given, so a later option overrides
 * an earlier one.  All problems are collected, not just the first.
 *
 * @param[in]     argc    Number of arguments.
 * @param[in]     argv    The arguments.
 * @param[in,out] s       Settings that the options change.
 * @param[in,out] o       Start-up options; the caller initializes it (all false / empty).
 * @param[out]    errors  One line per problem, empty if there were none.
 * @return true if every argument was valid.
 */
bool ParseCommandLine(int argc, wchar_t** argv, Settings& s, CmdOptions& o, std::wstring& errors)
{
    errors.clear();
    for (int i = 0; i < argc; i++) {
        std::wstring arg = argv[i];
#ifdef _WIN32
        bool isOpt = arg.size() > 1 && (arg[0] == L'-' || arg[0] == L'/');     // /option is the Windows style
#else
        bool isOpt = arg.size() > 1 && arg[0] == L'-';                        // on Linux a leading / is a path
#endif

        if (!isOpt) {                                   // a bare argument names the settings file
            if (o.hasConfig && o.configFile != arg) errors += L"  " + arg + L": a second settings file was given\n";
            else { o.hasConfig = true; o.configFile = arg; }
            continue;
        }

        std::wstring name = arg.substr(arg[0] == L'-' && arg.size() > 2 && arg[1] == L'-' ? 2 : 1);
        std::wstring value; bool hasEq = false;
        size_t eq = name.find(L'=');
        if (eq != std::wstring::npos) { value = name.substr(eq + 1); name = name.substr(0, eq); hasEq = true; }
        name = Lower(name);

        const OptDef* d = NULL;
        for (int k = 0; k < OPT_COUNT; k++)
            if (name == OPTS[k].name || (OPTS[k].alias && name == OPTS[k].alias) || (name == L"?" && OPTS[k].id == O_HELP))
                { d = &OPTS[k]; break; }
        if (!d) { errors += L"  " + arg + L": unknown option\n"; continue; }

        bool on = true;
        if (d->kind == K_FLAG) {
            if (hasEq) { errors += L"  " + arg + L": this option takes no value\n"; continue; }
        } else if (d->kind == K_BOOL) {
            bool b;
            if (hasEq) {
                if (!ParseBoolWord(value, &b)) { errors += L"  " + arg + L": use on or off\n"; continue; }
                on = b;
            } else if (i + 1 < argc && ParseBoolWord(argv[i + 1], &b)) {
                on = b; i++;
            }
        } else if (!hasEq) {                            // K_VALUE: the value is the next argument
            if (i + 1 >= argc) { errors += L"  " + arg + L": a value is required\n"; continue; }
            value = argv[++i];
        }
        ApplyOption(*d, L"--" + std::wstring(d->name), value, on, s, o, errors);
    }
    return errors.empty();
}

/**
 * @brief  Build the usage text from the option table.
 * @return The text, one option per line, grouped by section.
 */
std::wstring CommandLineUsage()
{
    std::wstring t = L"Usage: PCDServerStatus [options] [settings-file]\n\n"
                     L"Options are applied on top of the settings file (the default one, or the file\n"
                     L"named with --config), in the order given.  On/off options accept on, off,\n"
                     L"true, false, yes, no, 1 or 0; with no value they mean on.\n";
    for (int k = 0; k < OPT_COUNT; k++) {
        const OptDef& d = OPTS[k];
        if (d.group) t += std::wstring(L"\n") + d.group + L":\n";
        std::wstring left = L"  --" + std::wstring(d.name);
        if (d.arg[0]) left += std::wstring(L" ") + d.arg;
        if (d.alias) left += std::wstring(L", -") + d.alias;
        if (left.size() < 34) left.append(34 - left.size(), L' '); else left += L"  ";
        t += left + d.help + L"\n";
    }
    t += L"\nExamples:\n"
         L"  PCDServerStatus --panel off --auto-fit --ping on --address 10.0.0.5\n"
         L"  PCDServerStatus --config mission1.ini\n"
         L"  PCDServerStatus --launch \"2027-03-14 09:30:00\" --met-size 60 --save-only\n";
    return t;
}

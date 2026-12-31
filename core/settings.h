/**
 * @file    settings.h
 * @brief   The user settings and their persistence in the INI file.
 * @ingroup mod_settings
 *
 * The INI file has three sections: [Clock], [Ping] and [Application].
 */
#pragma once
#include "platform.h"

/**
 * All user-configurable settings.  These are what is saved to and loaded from
 * the INI file; the comments show the INI section each member belongs to.
 */
struct Settings {
    // [Clock]
    wchar_t  fontName[LF_FACESIZE]; ///< Typeface name used for the time display.
    int      fontSize;              ///< Font height of the GMT time in 96-DPI pixels (the MET is metScale percent of it) (MIN_FONT..MAX_FONT); scaled by the display DPI when drawn.
    bool     showMet;               ///< true: display the Mission Elapsed Time.
    int      gmtAdjust;             ///< Seconds added to the real GMT (negative to subtract), MIN_GMT_ADJ..MAX_GMT_ADJ; applies to the GMT time and the MET.
    int      metScale;              ///< MET size as a percentage of the GMT size (MIN_MET_PCT..MAX_MET_PCT; 100 = same size).
    SYSTEMTIME launch;              ///< Launch date/time in GMT (only year..second are used).
    bool     autoFit;               ///< true: size the text to fit the window (GMT and MET together).
    bool     showSeconds;           ///< true: include seconds in the GMT time and the MET.
    bool     useLocal;              ///< true: the main clock shows the local system time (captioned LOCAL) instead of GMT.
    bool     use24h;                ///< true: 24-hour time; false: 12-hour with AM/PM.
    COLORREF textColor;             ///< Color of the GMT and MET text.
    COLORREF sepColor;              ///< Color of the colons and the MET "T+" / "T-" prefix.
    // [Ping]
    bool     pingEnabled;           ///< true: ping monitoring is active.
    wchar_t  address[ADDR_CHARS];   ///< Host name or IPv4 address (dotted-quad) to ping.
    int      intervalSec;           ///< Seconds between pings (MIN_INTERVAL..MAX_INTERVAL).
    COLORREF onColor;               ///< Window background when the last ping succeeded.
    COLORREF offColor;              ///< Window background when the last ping failed.
    // [Application]
    COLORREF bgColor;               ///< Normal window background (ping off or no result yet).
    int      winX;                  ///< Restored window left edge, screen coordinates.
    int      winY;                  ///< Restored window top edge, screen coordinates.
    int      winW;                  ///< Restored window width in physical pixels at winDpi.
    int      winH;                  ///< Restored window height in physical pixels at winDpi.
    int      winDpi;                ///< DPI the window size was saved at (96 = 100% scaling).
    bool     maximized;             ///< true: window was maximized.
    bool     showPanel;             ///< true: the control panel is visible.
    bool     saveOnExit;            ///< true: save settings automatically on exit.
    bool     startFullscreen;       ///< true: start in full-screen mode.
    bool     centerOffscreen;       ///< true: at start-up, move an off-screen window to the center of the nearest monitor.
};

/** The current (live) settings. */
extern Settings g;

/** true while the window is in full-screen mode (the title bar, menu and control panel are hidden). */
extern bool g_fullscreen;

/** @return true if the control panel is on screen: it is switched on and the window is not full-screen. */
inline bool PanelShown() { return g.showPanel && !g_fullscreen; }

/** Full path of the INI file (the executable's path with an .ini extension). */
extern std::wstring g_iniPath;

void TrimInPlace(wchar_t* s);

// ---- Supplied by the platform / front end (see src/winsettings.cpp and core/inifile.cpp)

/** @return true if the settings file exists. */
bool         IniFileExists();

/**
 * @brief  Read a string value from the settings file.
 *
 * @param[in] sec  Section name.
 * @param[in] key  Key name.
 * @param[in] def  Value returned when the key does not exist.
 * @return The value, or @p def.
 */
std::wstring IniReadString(const wchar_t* sec, const wchar_t* key, const wchar_t* def);

/**
 * @brief  Write a string value to the settings file (other content of the file is kept).
 *
 * @param[in] sec  Section name.
 * @param[in] key  Key name.
 * @param[in] val  Value to store.
 * @return true on success.
 */
bool         IniWriteString(const wchar_t* sec, const wchar_t* key, const wchar_t* val);

/** Copy the window position, size and state into Settings (called by SaveSettings(); supplied by the front end). */
void         CaptureWindowSettings();

void SetDefaults();
bool LoadSettings();
bool SaveSettings();

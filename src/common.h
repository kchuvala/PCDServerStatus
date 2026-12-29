/**
 * @file    common.h
 * @brief   Definitions shared by every module: Windows headers, application
 *          constants, control and menu identifiers, and small helpers.
 * @ingroup mod_app
 *
 * Everything in this header is either a compile-time constant, a type, or a
 * trivial inline helper; the shared run-time state lives in the module that
 * owns it (see settings.h, panel.h, ping.h and display.h).
 */
#pragma once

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

// ---------------------------------------------------------------- constants
/** Application name; used as the title of message boxes. */
static const wchar_t* const APP_NAME = L"PCDServerStatus";

/** Resource ID of the application icon; must match the ID in PCDServerStatus.rc. */
static const int   IDI_APPICON   = 1;

/**
 * Enlargement of the control panel (group boxes, controls and their text), in
 * percent.  All panel dimensions are written for 100% and multiplied by this,
 * on top of the DPI scaling, for readability on high-DPI monitors.
 */
static const int   UI_ZOOM_PCT   = 150;

/** Height of the control panel at the bottom of the window, in pixels (before UI_ZOOM_PCT). */
static const int   PANEL_H       = 220;

/** Width of the control panel's controls, in pixels (before UI_ZOOM_PCT; the panel is centered). */
static const int   PANEL_W       = 770;

/** Height of the ping status strip drawn under the clock, in pixels. */
static const int   STATUS_H      = 28;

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

/** Identifier of the periodic user-interface refresh timer. */
static const UINT  TIMER_ID      = 1;

/** Period of the user-interface refresh timer, in milliseconds. */
static const UINT  TIMER_MS      = 250;

// --------------------------------------------------------------- identifiers
/** Identifiers of the child controls in the control panel. */
enum ControlId {
    CID_FONT = 101,   ///< Font selection combo box.
    CID_SIZE,         ///< Font size edit box.
    CID_SIZE_UD,      ///< Font size spin (up/down) control.
    CID_AUTOFIT,      ///< "Auto-fit to window" check box.
    CID_TEXTCOLOR,    ///< Text color button.
    CID_BGCOLOR,      ///< Background color button.
    CID_SECONDS,      ///< "Show seconds" check box.
    CID_H12,          ///< "12-hour" radio button.
    CID_H24,          ///< "24-hour" radio button.
    CID_PING_EN,      ///< "Enable ping" check box.
    CID_ADDR,         ///< Host name / IPv4 address edit box.
    CID_INTERVAL,     ///< Ping interval edit box (seconds).
    CID_INT_UD,       ///< Ping interval spin (up/down) control.
    CID_PINGNOW,      ///< "Ping now" button.
    CID_ONCOLOR,      ///< Online background color button.
    CID_OFFCOLOR,     ///< Offline background color button.
    CID_SAVE,         ///< "Save settings" button.
    CID_LOAD,         ///< "Load settings" button.
    CID_STATUS,       ///< Ping status label.
    CID_COUNTDOWN,    ///< Next-ping countdown label.
    CID_METSHOW,      ///< "Show MET" check box.
    CID_LAUNCH,       ///< Launch date/time picker (GMT).
    CID_METSCALE,     ///< MET size (percent of GMT size) edit box.
    CID_METSCALE_UD,  ///< MET size (percent of GMT size) spin control.
    CID_SEPCOLOR,     ///< Colon / "T+" prefix color button.
    CID_GMTADJ,       ///< GMT adjustment (seconds) edit box.
    CID_GMTADJ_UD,    ///< GMT adjustment (seconds) spin control.
    CID_LOCAL,        ///< "Show local time instead of GMT" check box.
    CID_STARTFS       ///< "Start in full screen" check box.
};

/** Identifiers of the menu commands. */
enum MenuId {
    IDM_SAVE = 201,   ///< File > Save Settings.
    IDM_LOAD,         ///< File > Load Settings.
    IDM_AUTOSAVE,     ///< File > Save Settings on Exit (toggle).
    IDM_CENTER,       ///< File > Center Window if Off-screen at Start-up (toggle).
    IDM_EXIT,         ///< File > Exit.
    IDM_SHOWPANEL,    ///< View > Show Controls (toggle).
    IDM_HELP,         ///< Help > Keyboard Shortcuts.
    IDM_VIEW_MET,     ///< View > Show MET (toggle).
    IDM_VIEW_SECONDS, ///< View > Show Seconds (toggle).
    IDM_VIEW_24H,     ///< View > 24-Hour Time (toggle).
    IDM_VIEW_LOCAL,   ///< View > Local Time instead of GMT (toggle).
    IDM_VIEW_AUTOFIT, ///< View > Auto-fit to Window (toggle).
    IDM_VIEW_FULLSCREEN ///< View > Full Screen (toggle; F11).
};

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

// ------------------------------------------------------- application-wide handles
/** Handle of this application instance (set by WinMain()). */
extern HINSTANCE    g_hInst;

/** Handle of the main window. */
extern HWND         g_hwnd;

/** Handle of the main window's menu bar. */
extern HMENU        g_hMenu;

/** Get the window's restored (not full-screen, not maximized) placement; see main.cpp. */
bool GetRestoredPlacement(WINDOWPLACEMENT* wp);

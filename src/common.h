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

#include "platform.h"

// ---------------------------------------------------------------- constants
/** Resource ID of the application icon; must match the ID in PCDServerStatus.rc. */
static const int   IDI_APPICON   = 1;

/** Resource ID (type RCDATA) of the embedded user's guide, doc/users-guide.html; must match PCDServerStatus.rc. */
static const int   IDR_USERGUIDE = 2;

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
    IDM_SHOWPANEL,    ///< View > Settings... (toggle).
    IDM_HELP,         ///< Help > Keyboard Shortcuts.
    IDM_USERGUIDE,    ///< Help > User's Guide.
    IDM_ABOUT,        ///< Help > About.
    IDM_VIEW_MET,     ///< View > Show MET (toggle).
    IDM_VIEW_SECONDS, ///< View > Show Seconds (toggle).
    IDM_VIEW_24H,     ///< View > 24-Hour Time (toggle).
    IDM_VIEW_LOCAL,   ///< View > Local Time instead of GMT (toggle).
    IDM_VIEW_AUTOFIT, ///< View > Auto-fit to Window (toggle).
    IDM_VIEW_FULLSCREEN ///< View > Full Screen (toggle; F11).
};

// ------------------------------------------------------- application-wide handles
/** Handle of this application instance (set by WinMain()). */
extern HINSTANCE    g_hInst;

/** Handle of the main window. */
extern HWND         g_hwnd;

/** Handle of the main window's menu bar. */
extern HMENU        g_hMenu;

/** Get the window's restored (not full-screen, not maximized) placement; see main.cpp. */
bool GetRestoredPlacement(WINDOWPLACEMENT* wp);

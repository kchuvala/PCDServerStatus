/**
 * @file    panel.h
 * @brief   The control panel at the bottom of the window: creation, layout and synchronization with the settings.
 * @ingroup mod_panel
 */
#pragma once
#include "common.h"

/** Font used by the control panel, sized for the current DPI (see RebuildGuiFont()). */
extern HFONT g_guiFont;

/** true while the program itself is changing controls, so that their change
 *  notifications are ignored. */
extern bool g_updating;

/** Font selection combo box. */
extern HWND g_hFont;

/** Font size edit box. */
extern HWND g_hSize;

/** Font size spin control. */
extern HWND g_hSizeUd;

/** Host name / IPv4 address edit box. */
extern HWND g_hAddr;

/** Ping interval edit box. */
extern HWND g_hInterval;

/** Ping interval spin control. */
extern HWND g_hIntUd;

/** Ping status label. */
extern HWND g_hStatus;

/** Next-ping countdown label. */
extern HWND g_hCount;

/** "Ping now" button. */
extern HWND g_hPingNow;

/** "Auto-fit to window" check box. */
extern HWND g_hAutoFit;

/** "Show seconds" check box. */
extern HWND g_hSeconds;

/** "12-hour" radio button. */
extern HWND g_hH12;

/** "24-hour" radio button. */
extern HWND g_hH24;

/** "Enable ping" check box. */
extern HWND g_hPingEn;

/** "Show MET" check box. */
extern HWND g_hShowMet;
/** "Show local time instead of GMT" check box. */
extern HWND g_hLocal;
/** "Start in full screen" check box. */
extern HWND g_hStartFs;

/** Launch date/time picker. */
extern HWND g_hLaunch;

/** MET size (percent of GMT size) edit box. */
extern HWND g_hMetScale;

/** MET size (percent of GMT size) spin control. */
extern HWND g_hMetScaleUd;
/** GMT adjustment edit box (seconds, may be negative). */
extern HWND g_hGmtAdj;
/** GMT adjustment spin control. */
extern HWND g_hGmtAdjUd;

void RebuildGuiFont();
void SetLabel(HWND h, const std::wstring& s);
void SetSizeControl();
void UpdateEnables();
void SyncControlsFromSettings();
void ToggleOption(HWND hwnd, int controlId);
void SyncAddressFromControl();
void PanelOrigin(HWND hwnd, int* x0, int* y0);
void DrawGroupFrame(HDC hdc, int x, int y, int w, int h, const wchar_t* caption);
void LayoutControls(HWND hwnd);
void CreateControls(HWND hwnd);
bool PickColor(HWND owner, COLORREF& c);
COLORREF* ColorForId(int id);
void DrawColorButton(const DRAWITEMSTRUCT* di, COLORREF color);

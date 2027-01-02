/**
 * @file    app.h
 * @brief   Declarations shared by the modules of the GTK front end.
 * @ingroup mod_gtk
 *
 * The GTK front end (gtk/) is the Linux counterpart of the Win32 front end (src/).  Both
 * use the same portable core (core/): the settings, the time and ping logic, and the
 * command line.  This header declares what the GTK modules share with each other.
 */
#pragma once
#include <gtk/gtk.h>
#include <string>
#include "platform.h"
#include "settings.h"
#include "textconv.h"

/** Name of the application, used for message boxes and the window title. */
#define APP_TITLE "PCDServerStatus"

/** Period of the user-interface refresh timer, in milliseconds. */
static const guint TIMER_MS = 250;

/** Height of the ping status strip drawn under the clock, in pixels. */
static const int STATUS_H = 28;

/** Options that can be toggled by a shortcut, a menu item or a control. */
enum OptionId { OPT_MET, OPT_SECONDS, OPT_24H, OPT_LOCAL, OPT_AUTOFIT };

/**
 * @brief  Convert a wide string to UTF-8 for GTK.
 *
 * @param[in] w  The window or widget that sent the signal.
 * @return The converted string.
 */
inline std::string U8(const std::wstring& w) { return WideToUtf8(w); }
/**
 * @brief  Convert UTF-8 text from GTK to a wide string.
 *
 * @param[in] s  The text (NULL is treated as empty).
 * @return The converted string.
 */
inline std::wstring W(const char* s) { return Utf8ToWide(s ? s : ""); }

// ---- gtk_main.cpp
extern GtkWidget*  g_win;          ///< The main window.
extern GtkWidget*  g_area;         ///< The drawing area that shows the clock.
extern bool        g_updating;     ///< true while the program itself updates controls (their handlers must ignore it).
extern std::wstring g_lastSig;     ///< Text last drawn; the display is repainted only when it changes.
void OnTick();
void InvalidateDisplay();
void ApplyLayout();
void SetFullScreen(bool on);
void ShowMessage(GtkMessageType type, const std::wstring& text);
void ActionSave();
void ActionLoad();
void UpdateMenuChecks();
void ToggleOption(OptionId id);
void ChangeMetScale(int delta);
void ToggleControls();
void ToggleAutoSave();
void ToggleCenter();

// ---- gtk_display.cpp
extern bool g_fitChanged;          ///< Auto-fit changed the font size while painting; the size control needs updating.
gboolean DrawClock(GtkWidget* w, cairo_t* cr, gpointer data);

// ---- gtk_panel.cpp
GtkWidget* BuildPanel();
void SyncControlsFromSettings();
void SetStatusLabels(const std::wstring& status, const std::wstring& countdown);
void ToggleOptionControl(OptionId id);
void PingNowClicked();
void UpdateSizeControl();

// ---- gtk_ping.cpp
void StartPing();

// ---- gtk_help.cpp
void ShowHelp();
void ShowUserGuide();
void ShowAbout();
std::string IconFilePath();

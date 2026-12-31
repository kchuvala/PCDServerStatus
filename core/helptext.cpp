/**
 * @file    helptext.cpp
 * @brief   The table of keyboard and mouse shortcuts for the help screen.
 * @ingroup mod_help
 */
#include "helptext.h"

/** The keyboard and mouse shortcuts listed on the help screen. */
static const HelpRow HELP_ROWS[] = {
    { L"O  or  o",        L"Show or hide the settings panel" },
    { L"+",               L"Increase the MET size (5% steps, up to 300% of GMT)" },
    { L"-",               L"Decrease the MET size (5% steps, down to 10% of GMT)" },
    { L"S  or  s",        L"Save settings to the configuration file" },
    { L"L  or  l",        L"Load settings from the configuration file" },
    { L"P  or  p",        L"Ping now" },
    { L"M  or  m",        L"Show or hide the Mission Elapsed Time (MET)" },
    { L"G  or  g",        L"Switch the main clock between local time and GMT" },
    { L":  or  ;",        L"Show or hide seconds (GMT and MET)" },
    { L"Mouse wheel",     L"Scale the MET display up or down (hold Ctrl for 1% steps)" },
    { L"F11  (Esc exits)", L"Switch full-screen mode on or off; Esc leaves it" },
    { L"H, h, ?  or  F1", L"Show this help screen" },
};

/*
 * Help-window layout, in 96-DPI units before UiScale().  Everything below the
 * table is placed from the row count, so adding a shortcut moves the note, the
 * OK button and the window bottom down instead of overlapping them.
 */
static const int HELP_ROW_TOP   = 52;    ///< Top of the first table row.
static const int HELP_ROW_PITCH = 30;    ///< Distance between table rows.
static const int HELP_NOTE_GAP  = 10;    ///< Gap between the last row and the note.
static const int HELP_NOTE_H    = 58;    ///< Height reserved for the note (up to three lines).
static const int HELP_BTN_GAP   = 12;    ///< Gap between the note and the OK button.
static const int HELP_BTN_W     = 90;    ///< OK button width.
static const int HELP_BTN_H     = 28;    ///< OK button height.
static const int HELP_BOTTOM    = 16;    ///< Margin below the OK button.
static const int HELP_CLIENT_W  = 520;   ///< Client-area width.

/**
 * @brief  Get the shortcuts to list on the help screen.
 *
 * @param[out] count  Receives the number of rows.
 * @return Pointer to the first row.
 */
const HelpRow* HelpRows(int* count)
{
    *count = (int)(sizeof(HELP_ROWS) / sizeof(HELP_ROWS[0]));
    return HELP_ROWS;
}

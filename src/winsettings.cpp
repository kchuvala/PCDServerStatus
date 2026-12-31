/**
 * @file    winsettings.cpp
 * @brief   Windows side of the settings file: INI access through the profile API, and capture of the window placement.
 * @ingroup mod_settings
 */
#include "settings.h"
#include "dpi.h"

/**
 * @brief  Test whether the settings file exists.
 *
 * @return true if the file named by g_iniPath exists.
 */
bool IniFileExists()
{
    return GetFileAttributesW(g_iniPath.c_str()) != INVALID_FILE_ATTRIBUTES;
}

// Implements IniReadString() as declared in settings.h.
std::wstring IniReadString(const wchar_t* sec, const wchar_t* key, const wchar_t* def)
{
    wchar_t buf[512];
    GetPrivateProfileStringW(sec, key, def, buf, 512, g_iniPath.c_str());
    return buf;
}

// Implements IniWriteString() as declared in settings.h.
bool IniWriteString(const wchar_t* sec, const wchar_t* key, const wchar_t* val)
{
    return WritePrivateProfileStringW(sec, key, val, g_iniPath.c_str()) != FALSE;
}

/**
 * @brief  Record the window's restored position and size, DPI and maximized state in the settings.
 *
 * Called by SaveSettings().  Does nothing if there is no window (for example with --save-only).
 *
 * Output: none (void); the global Settings object is updated.
 */
void CaptureWindowSettings()
{
    WINDOWPLACEMENT wp = {}; wp.length = sizeof(wp);
    if (g_hwnd && GetRestoredPlacement(&wp)) {
        g.winX = wp.rcNormalPosition.left;
        g.winY = wp.rcNormalPosition.top;
        g.winW = wp.rcNormalPosition.right - wp.rcNormalPosition.left;
        g.winH = wp.rcNormalPosition.bottom - wp.rcNormalPosition.top;
        g.winDpi = (int)g_dpi;
        g.maximized = (wp.showCmd == SW_SHOWMAXIMIZED) || (wp.flags & WPF_RESTORETOMAXIMIZED);
    }
}

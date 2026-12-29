/**
 * @file    input.cpp
 * @brief   Keyboard shortcuts and mouse-wheel handling.
 * @ingroup mod_input
 */
#include "input.h"
#include "settings.h"
#include "panel.h"
#include "display.h"
#include "help.h"

/**
 * @brief  Tell whether a window is one that accepts typed text.
 *
 * The keyboard shortcuts must not fire while the user is typing in an edit box,
 * a combo box (type-ahead) or the launch date/time picker.
 *
 * @param[in] h  Window that has the keyboard focus (may be NULL).
 * @return true for edit, combo box, list box and date/time picker windows.
 */
static bool IsTextInputWindow(HWND h)
{
    if (!h) return false;
    wchar_t cls[48] = L"";
    GetClassNameW(h, cls, 48);
    return _wcsicmp(cls, L"Edit") == 0 || _wcsicmp(cls, L"ComboBox") == 0 ||
           _wcsicmp(cls, L"ComboLBox") == 0 || _wcsicmp(cls, DATETIMEPICK_CLASSW) == 0;
}

/**
 * @brief  Change the MET size (percent of the GMT size) by a signed amount.
 *
 * The result is limited to MIN_MET_PCT..MAX_MET_PCT; the spin control and the
 * display are updated.
 *
 * @param[in] hwnd   Main window handle.
 * @param[in] delta  Percentage points to add (negative to subtract).
 * Output: none (void).
 */
static void AdjustMetScale(HWND hwnd, int delta)
{
    int v = Clamp(g.metScale + delta, MIN_MET_PCT, MAX_MET_PCT);
    if (v == g.metScale) return;
    g.metScale = v;
    g_updating = true;
    SendMessageW(g_hMetScaleUd, UDM_SETPOS32, 0, g.metScale);
    g_updating = false;
    InvalidateDisplay(hwnd);
}

/**
 * @brief  Handle a mouse-wheel turn by scaling the MET display.
 *
 * Wheel up increases and wheel down decreases the MET size by MET_SCALE_STEP
 * percentage points per notch (1 point per notch while Ctrl is held).  Partial
 * notches from high-resolution wheels are accumulated.  A drop-down font list
 * that is open keeps the wheel for itself.
 *
 * @param[in] hwnd  Main window handle.
 * @param[in] wp    The WM_MOUSEWHEEL wParam (wheel delta and key state).
 * @return true if the wheel turn was used; false if it should be handled normally.
 */
bool HandleMouseWheel(HWND hwnd, WPARAM wp)
{
    if (SendMessageW(g_hFont, CB_GETDROPPEDSTATE, 0, 0)) return false;
    static int accum = 0;
    accum += GET_WHEEL_DELTA_WPARAM(wp);
    int notches = accum / WHEEL_DELTA;
    if (notches == 0) return true;
    accum -= notches * WHEEL_DELTA;
    int step = (GET_KEYSTATE_WPARAM(wp) & MK_CONTROL) ? 1 : MET_SCALE_STEP;
    AdjustMetScale(hwnd, notches * step);
    return true;
}

/**
 * @brief  Handle the colon / semicolon key from the key-down message.
 *
 * The ":" and ";" shortcut is recognized here as well as from WM_CHAR, because
 * it is on the punctuation key, which some keyboard layouts and input methods
 * do not turn into a WM_CHAR for the main window.  The character the key would
 * type is worked out with the current keyboard layout and shift state, without
 * changing the keyboard state, so a layout where that key is something else
 * (for example an accented letter) is not affected.
 *
 * @param[in] hwnd  Main window handle.
 * @param[in] vk    The WM_KEYDOWN virtual-key code.
 * @param[in] lp    The WM_KEYDOWN lParam (scan code and auto-repeat flag).
 * @return true if the key was the colon / semicolon shortcut and has been handled
 *         (the caller must then not translate the message into a character).
 */
bool HandleShortcutKey(HWND hwnd, WPARAM vk, LPARAM lp)
{
    if (vk != VK_OEM_1) return false;
    if (IsTextInputWindow(GetFocus())) return false;
    BYTE state[256];
    if (!GetKeyboardState(state)) return false;
    wchar_t buf[8] = L"";
    HKL layout = GetKeyboardLayout(0);
    UINT scan = (UINT)((lp >> 16) & 0xFF);
    int n = ToUnicodeEx((UINT)vk, scan, state, buf, 8, 0x4, layout);     // 0x4: do not change the keyboard state
    if (n != 1 || (buf[0] != L':' && buf[0] != L';')) return false;
    if (!(lp & (1 << 30))) ToggleOption(hwnd, CID_SECONDS);
    return true;
}

/**
 * @brief  Handle a typed character as a keyboard shortcut.
 *
 * The shortcuts are: O show/hide the settings panel; + (or =) increase and -
 * decrease the MET size by MET_SCALE_STEP percent; S save settings; L load
 * settings; P ping now; M show/hide the MET; G toggle local time / GMT; : or ; toggle the display of seconds; H or ? show the help screen (F1, F11 and Esc (to leave full-screen mode) are handled in the
 * message loop).  Letters are case-insensitive.  Nothing happens while
 * a text-entry control has the keyboard focus, so typing in a box still works.
 *
 * @param[in] hwnd   Main window handle.
 * @param[in] ch     The character typed (from WM_CHAR).
 * @param[in] lp     The WM_CHAR lParam (used to ignore key auto-repeat).
 * @return true if the character was a shortcut and has been handled.
 */
bool HandleShortcut(HWND hwnd, wchar_t ch, LPARAM lp)
{
    if (IsTextInputWindow(GetFocus())) return false;
    bool repeat = (lp & (1 << 30)) != 0;

    switch (ch) {
    case L'o': case L'O':
        if (repeat || g_fullscreen) return true;      // the panel stays hidden in full-screen mode
        if (g.showPanel) SetFocus(hwnd);          // the focused control is about to be hidden
        SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDM_SHOWPANEL, 0), 0);
        return true;
    case L'+': case L'=': case L'-':
        AdjustMetScale(hwnd, (ch == L'-') ? -MET_SCALE_STEP : MET_SCALE_STEP);
        return true;
    case L's': case L'S':
        if (!repeat) SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDM_SAVE, 0), 0);
        return true;
    case L'l': case L'L':
        if (!repeat) SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDM_LOAD, 0), 0);
        return true;
    case L'p': case L'P':
        if (!repeat) SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(CID_PINGNOW, BN_CLICKED), 0);
        return true;
    case L'm': case L'M':
        if (!repeat) ToggleOption(hwnd, CID_METSHOW);
        return true;
    case L'g': case L'G':
        if (!repeat) ToggleOption(hwnd, CID_LOCAL);
        return true;
    case L':': case L';':
        if (!repeat) ToggleOption(hwnd, CID_SECONDS);
        return true;
    case L'h': case L'H': case L'?':
        if (!repeat) ShowHelp(hwnd);
        return true;
    }
    return false;
}

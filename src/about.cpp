/**
 * @file    about.cpp
 * @brief   Help > User's Guide and Help > About (Windows).
 * @ingroup mod_help
 */
#include "help.h"
#include <shellapi.h>

/// Names of the user's guide file, in order of preference: the rendered page, then the Markdown source.
static const wchar_t* const GUIDE_NAMES[] = { L"users-guide.html", L"users-guide.md" };

/**
 * @brief  Look for the user's guide file near the program (the HTML page first, then the Markdown file).
 *
 * The folders tried are: the program's own folder, its doc\ sub-folder, and doc\ one and two
 * levels up (so the guide is found when the program is run from build\ inside the project).
 *
 * @param[out] found  Receives the full path of the guide when it is found.
 * @param[out] tried  Receives the list of paths that were tried (for the error message).
 * @return true if the file was found.
 */
static bool FindUserGuide(std::wstring& found, std::wstring& tried)
{
    wchar_t exe[MAX_PATH];
    DWORD n = GetModuleFileNameW(NULL, exe, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    std::wstring dir(exe);
    dir.erase(dir.find_last_of(L'\\') + 1);          // keep the trailing backslash

    const wchar_t* rel[] = { L"", L"doc\\", L"..\\doc\\", L"..\\..\\doc\\" };
    for (const wchar_t* name : GUIDE_NAMES) {
        for (const wchar_t* r : rel) {
            wchar_t full[MAX_PATH];
            std::wstring cand = dir + r + name;
            DWORD len = GetFullPathNameW(cand.c_str(), MAX_PATH, full, NULL);
            if (len == 0 || len >= MAX_PATH) continue;
            tried += std::wstring(L"\n  ") + full;
            DWORD attr = GetFileAttributesW(full);
            if (attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY)) { found = full; return true; }
        }
    }
    return false;
}

/**
 * @brief  Open the user's guide (users-guide.html, or users-guide.md if there is no HTML page)
 *         in the program associated with that file type (normally the web browser), or in Notepad if there is none.
 *
 * @param[in] owner  The main window.
 * Output: none (void).
 */
void ShowUserGuide(HWND owner)
{
    std::wstring path, tried;
    if (!FindUserGuide(path, tried)) {
        std::wstring msg = std::wstring(L"The user's guide (") + GUIDE_NAMES[0] + L") was not found.\n"
                           L"Keep it in the same folder as the program, or in a doc folder next to it.\n\nLooked for:" + tried;
        MessageBoxW(owner, msg.c_str(), APP_NAME, MB_OK | MB_ICONINFORMATION);
        return;
    }
    INT_PTR r = (INT_PTR)ShellExecuteW(owner, L"open", path.c_str(), NULL, NULL, SW_SHOWNORMAL);
    if (r <= 32) {
        std::wstring arg = L"\"" + path + L"\"";
        r = (INT_PTR)ShellExecuteW(owner, L"open", L"notepad.exe", arg.c_str(), NULL, SW_SHOWNORMAL);
    }
    if (r <= 32) MessageBoxW(owner, (L"Could not open the user's guide:\n" + path).c_str(), APP_NAME, MB_OK | MB_ICONWARNING);
}

/**
 * @brief  Show the About box: the program icon, name, version, author and license.
 *
 * @param[in] owner  The main window.
 * Output: none (void).
 */
void ShowAbout(HWND owner)
{
    std::wstring text = std::wstring(APP_NAME) + L"  version " + APP_VERSION + L"\n"
        L"A large-format GMT clock, Mission Elapsed Time display and ping status monitor.\n\n"
        L"Author: " + APP_AUTHOR + L"\n"
        L"Copyright (c) 2026 " + APP_AUTHOR + L"\n"
        L"Released under the MIT License.\n\n" + APP_WEBSITE;
    std::wstring title = std::wstring(L"About ") + APP_NAME;

    MSGBOXPARAMSW mb = {};
    mb.cbSize = sizeof(mb);
    mb.hwndOwner = owner;
    mb.hInstance = g_hInst;
    mb.lpszText = text.c_str();
    mb.lpszCaption = title.c_str();
    mb.dwStyle = MB_OK | MB_USERICON;
    mb.lpszIcon = MAKEINTRESOURCEW(IDI_APPICON);
    MessageBoxIndirectW(&mb);
}

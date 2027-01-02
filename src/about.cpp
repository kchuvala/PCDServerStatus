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
 * @brief  Write the user's guide that is embedded in the program to a temporary file.
 *
 * The page is stored in the executable as resource IDR_USERGUIDE.  A browser needs a real file,
 * so it is written to %TEMP%\\PCDServerStatus\\users-guide.html (in the user's own temporary folder),
 * replacing any earlier copy so that it always matches this version of the program.
 *
 * @param[out] path  Receives the full path of the file.
 * @return true if the file was written (or an earlier copy is in place and cannot be replaced).
 */
static bool ExtractEmbeddedGuide(std::wstring& path)
{
    HRSRC res = FindResourceW(g_hInst, MAKEINTRESOURCEW(IDR_USERGUIDE), (LPCWSTR)RT_RCDATA);
    if (!res) return false;
    HGLOBAL mem = LoadResource(g_hInst, res);
    DWORD size = SizeofResource(g_hInst, res);
    const void* data = mem ? LockResource(mem) : NULL;
    if (!data || size == 0) return false;

    wchar_t tmp[MAX_PATH];
    DWORD n = GetTempPathW(MAX_PATH, tmp);
    if (n == 0 || n >= MAX_PATH) return false;
    std::wstring dir = std::wstring(tmp) + L"PCDServerStatus";
    CreateDirectoryW(dir.c_str(), NULL);             // fine if it already exists
    path = dir + L"\\users-guide.html";

    HANDLE f = CreateFileW(path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE) {                 // e.g. still open in a browser: use the copy that is already there
        DWORD attr = GetFileAttributesW(path.c_str());
        return attr != INVALID_FILE_ATTRIBUTES && !(attr & FILE_ATTRIBUTE_DIRECTORY);
    }
    DWORD written = 0;
    BOOL ok = WriteFile(f, data, size, &written, NULL) && written == size;
    CloseHandle(f);
    return ok != FALSE;
}

/**
 * @brief  Open the user's guide in the web browser (or the program associated with .html files).
 *
 * The guide is built into the executable (see ExtractEmbeddedGuide()), so it is always available.  Only if that
 * fails is a users-guide.html or users-guide.md file searched for near the program (see FindUserGuide()).
 *
 * @param[in] owner  The main window.
 * Output: none (void).
 */
void ShowUserGuide(HWND owner)
{
    std::wstring path, tried;
    if (!ExtractEmbeddedGuide(path) && !FindUserGuide(path, tried)) {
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

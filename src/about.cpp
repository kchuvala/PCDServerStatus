/**
 * @file    about.cpp
 * @brief   Help > User's Guide and Help > About (Windows).
 * @ingroup mod_help
 */
#include "help.h"
#include "dpi.h"
#include "panel.h"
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

// ---------------------------------------------------------------- About box
/** Window class name of the About box. */
static const wchar_t* ABOUT_CLASS = L"PCDServerStatusAbout";

/** Control ID of the web-address link in the About box. */
static const int ID_ABOUT_LINK = 301;

// Layout of the About box, in 96-DPI units (scaled with UiScale()).
static const int ABOUT_CLIENT_W = 470;   ///< Client width.
static const int ABOUT_CLIENT_H = 214;   ///< Client height.
static const int ABOUT_ICON     = 64;    ///< Icon size.
static const int ABOUT_TEXT_X   = 104;   ///< Left edge of the text column.
static const int ABOUT_TEXT_W   = 346;   ///< Width of the text column.

/** Font used for the link: the GUI font, underlined (created with the window, freed with it). */
static HFONT g_linkFont = NULL;

/**
 * @brief  Window procedure of the About box.
 *
 * Shows the program icon, the text, a link to the project page (an owner-drawn button, so it can be
 * reached with the keyboard) and the OK button.  Closing re-enables the main window first so that
 * it gets the focus back.
 *
 * @param[in] hwnd  About window handle.
 * @param[in] msg   Message identifier.
 * @param[in] wp    First message parameter.
 * @param[in] lp    Second message parameter.
 * @return Message-specific result; unhandled messages go to DefWindowProc().
 */
static LRESULT CALLBACK AboutProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp)
{
    switch (msg) {
    case WM_CREATE: {
        HICON icon = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON, UiScale(ABOUT_ICON), UiScale(ABOUT_ICON), 0);
        HWND ic = CreateWindowExW(0, L"STATIC", NULL, WS_CHILD | WS_VISIBLE | SS_ICON,
                                  UiScale(20), UiScale(20), UiScale(ABOUT_ICON), UiScale(ABOUT_ICON), hwnd, NULL, g_hInst, NULL);
        SendMessageW(ic, STM_SETICON, (WPARAM)icon, 0);
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)icon);

        std::wstring text = std::wstring(APP_NAME) + L"   version " + APP_VERSION + L"\n\n"
            L"A large-format GMT clock, Mission Elapsed Time display and ping status monitor.\n\n"
            L"Author: " + APP_AUTHOR + L"\n"
            L"Copyright (c) 2026 " + APP_AUTHOR + L"\n"
            L"Released under the MIT License.";
        HWND tx = CreateWindowExW(0, L"STATIC", text.c_str(), WS_CHILD | WS_VISIBLE | SS_LEFT,
                                  UiScale(ABOUT_TEXT_X), UiScale(20), UiScale(ABOUT_TEXT_W), UiScale(118), hwnd, NULL, g_hInst, NULL);
        SendMessageW(tx, WM_SETFONT, (WPARAM)g_guiFont, TRUE);

        HWND link = CreateWindowExW(0, L"BUTTON", L"Project Home on GitHub", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW,
                                    UiScale(ABOUT_TEXT_X), UiScale(144), UiScale(ABOUT_TEXT_W), UiScale(24), hwnd,
                                    (HMENU)(INT_PTR)ID_ABOUT_LINK, g_hInst, NULL);
        SendMessageW(link, WM_SETFONT, (WPARAM)g_guiFont, TRUE);

        LOGFONTW lf = {};
        GetObjectW(g_guiFont, sizeof(lf), &lf);
        lf.lfUnderline = TRUE;
        g_linkFont = CreateFontIndirectW(&lf);

        HWND ok = CreateWindowExW(0, L"BUTTON", L"OK", WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                  UiScale((ABOUT_CLIENT_W - 90) / 2), UiScale(ABOUT_CLIENT_H - 42), UiScale(90), UiScale(30), hwnd,
                                  (HMENU)(INT_PTR)IDOK, g_hInst, NULL);
        SendMessageW(ok, WM_SETFONT, (WPARAM)g_guiFont, TRUE);
        return 0;
    }

    case WM_DRAWITEM: {                               // the link: blue, underlined text, with a focus rectangle
        const DRAWITEMSTRUCT* d = (const DRAWITEMSTRUCT*)lp;
        if (d->CtlID != (UINT)ID_ABOUT_LINK) break;
        FillRect(d->hDC, &d->rcItem, GetSysColorBrush(COLOR_BTNFACE));
        HGDIOBJ old = SelectObject(d->hDC, g_linkFont ? g_linkFont : g_guiFont);
        SetBkMode(d->hDC, TRANSPARENT);
        SetTextColor(d->hDC, RGB(0, 0, 238));
        RECT tr = d->rcItem;
        DrawTextW(d->hDC, L"Project Home on GitHub", -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_NOPREFIX);
        SIZE sz = {};
        GetTextExtentPoint32W(d->hDC, L"Project Home on GitHub", 22, &sz);
        SelectObject(d->hDC, old);
        if (d->itemState & ODS_FOCUS) {
            RECT fr = { d->rcItem.left, d->rcItem.top + 2, d->rcItem.left + sz.cx + 4, d->rcItem.bottom - 2 };
            DrawFocusRect(d->hDC, &fr);
        }
        return TRUE;
    }

    case WM_SETCURSOR:                                // the hand cursor over the link
        if ((HWND)wp == GetDlgItem(hwnd, ID_ABOUT_LINK)) { SetCursor(LoadCursorW(NULL, IDC_HAND)); return TRUE; }
        break;

    case WM_COMMAND:
        if (LOWORD(wp) == ID_ABOUT_LINK) {
            ShellExecuteW(hwnd, L"open", APP_WEBSITE, NULL, NULL, SW_SHOWNORMAL);
            return 0;
        }
        if (LOWORD(wp) == IDOK || LOWORD(wp) == IDCANCEL) { SendMessageW(hwnd, WM_CLOSE, 0, 0); return 0; }
        break;

    case WM_CLOSE:
        if (HWND owner = GetWindow(hwnd, GW_OWNER)) EnableWindow(owner, TRUE);
        DestroyWindow(hwnd);
        return 0;

    case WM_DESTROY:
        if (g_linkFont) { DeleteObject(g_linkFont); g_linkFont = NULL; }
        if (HICON icon = (HICON)GetWindowLongPtrW(hwnd, GWLP_USERDATA)) DestroyIcon(icon);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

/**
 * @brief  Show the About box: the program icon, name, version, author and license, and a link to the project page.
 *
 * Modal: the main window is disabled until the box is closed (OK, Enter or Esc).
 *
 * @param[in] owner  The main window.
 * Output: none (void).
 */
void ShowAbout(HWND owner)
{
    static bool registered = false;
    if (!registered) {
        WNDCLASSEXW wc = {};
        wc.cbSize = sizeof(wc);
        wc.lpfnWndProc = AboutProc;
        wc.hInstance = g_hInst;
        wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
        wc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
        wc.lpszClassName = ABOUT_CLASS;
        wc.hIcon = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APPICON), IMAGE_ICON,
                                     GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), LR_SHARED);
        RegisterClassExW(&wc);
        registered = true;
    }

    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    RECT r = { 0, 0, UiScale(ABOUT_CLIENT_W), UiScale(ABOUT_CLIENT_H) };
    AdjustRectForDpi(&r, style, FALSE, g_dpi);
    int w = r.right - r.left, h = r.bottom - r.top;
    RECT orc; GetWindowRect(owner, &orc);
    int x = orc.left + ((orc.right - orc.left) - w) / 2;
    int y = orc.top + ((orc.bottom - orc.top) - h) / 3;
    HMONITOR mon = MonitorFromWindow(owner, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi = {}; mi.cbSize = sizeof(mi);
    if (GetMonitorInfoW(mon, &mi)) {                  // keep it fully on the screen
        x = Clamp(x, (int)mi.rcWork.left, (int)std::max<LONG>(mi.rcWork.left, mi.rcWork.right - w));
        y = Clamp(y, (int)mi.rcWork.top,  (int)std::max<LONG>(mi.rcWork.top,  mi.rcWork.bottom - h));
    }

    std::wstring title = std::wstring(L"About ") + APP_NAME;
    HWND about = CreateWindowExW(WS_EX_DLGMODALFRAME, ABOUT_CLASS, title.c_str(), style, x, y, w, h, owner, NULL, g_hInst, NULL);
    if (!about) return;
    EnableWindow(owner, FALSE);
    ShowWindow(about, SW_SHOW);
    UpdateWindow(about);
    SetForegroundWindow(about);
    SetFocus(GetDlgItem(about, IDOK));

    MSG m;
    while (IsWindow(about) && GetMessageW(&m, NULL, 0, 0) > 0) {
        if (m.message == WM_KEYDOWN && m.wParam == VK_ESCAPE && (m.hwnd == about || IsChild(about, m.hwnd))) {
            SendMessageW(about, WM_CLOSE, 0, 0);
            continue;
        }
        if (!IsDialogMessageW(about, &m)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    if (IsWindow(owner)) SetForegroundWindow(owner);
}

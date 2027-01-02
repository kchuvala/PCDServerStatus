/**
 * @file    gtk_main.cpp
 * @brief   The GTK front end for Linux: program entry, main window, menus, shortcuts and full-screen mode.
 * @ingroup mod_gtk
 *
 * Linux counterpart of src/main.cpp.  Everything that is not about windows and widgets
 * (settings, command line, time and ping logic) comes from the portable core in core/.
 */
#include "app.h"
#include "startup.h"
#include "clocktext.h"
#include "pingstate.h"
#include "placement.h"
#include <locale.h>
#include <unistd.h>
#include <limits.h>
#include <stdlib.h>

GtkWidget*   g_win = NULL;
GtkWidget*   g_area = NULL;
bool         g_updating = false;
std::wstring g_lastSig;
bool         g_fullscreen = false;

static GtkWidget* g_menubar = NULL;   ///< The menu bar (hidden in full-screen mode).
static GtkWidget* g_panel = NULL;     ///< The settings panel.

// The window's normal (not maximized, not full-screen) geometry, remembered for saving.
static int  g_normX = 0;             ///< Normal window left edge.
static int  g_normY = 0;             ///< Normal window top edge.
static int  g_normW = 0;             ///< Normal window width.
static int  g_normH = 0;             ///< Normal window height.
static bool g_haveNorm = false;      ///< true once a normal geometry has been recorded.
static bool g_maximized = false;     ///< true while the window is maximized.
static bool g_fsPending = false;     ///< a full-screen change was requested and not yet reported
static guint g_heldKey = 0;          ///< key currently held down (to ignore auto-repeat)

/// A check menu item and the function that tells whether it should be ticked.
struct MenuCheck {
    GtkWidget* item;     ///< The menu item.
    bool (*get)();       ///< Tells whether the item is ticked.
};
static std::vector<MenuCheck> g_checks;   ///< Every check item, for UpdateMenuChecks().

// ------------------------------------------------------------------ messages
/**
 * @brief  Show text to the user: on the terminal if started from one, otherwise in a message box.
 *
 * @param[in] text     The text (usage or an error report).
 * @param[in] isError  true to send it to the error stream / show an error icon.
 * Output: none (void).
 */
static void ShowTextToUser(const std::wstring& text, bool isError)
{
    std::string u = U8(text);
    if (isatty(isError ? 2 : 1) || !gtk_init_check(NULL, NULL)) {
        fputs(u.c_str(), isError ? stderr : stdout);
        if (u.empty() || u.back() != '\n') fputc('\n', isError ? stderr : stdout);
        return;
    }
    GtkWidget* d = gtk_message_dialog_new(NULL, GTK_DIALOG_MODAL, isError ? GTK_MESSAGE_ERROR : GTK_MESSAGE_INFO,
                                          GTK_BUTTONS_OK, "%s", u.c_str());
    gtk_window_set_title(GTK_WINDOW(d), APP_TITLE);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
}

/**
 * @brief  Show a message box over the main window.
 *
 * @param[in] type  GTK_MESSAGE_INFO, _WARNING or _ERROR.
 * @param[in] text  The message.
 * Output: none (void).
 */
void ShowMessage(GtkMessageType type, const std::wstring& text)
{
    GtkWidget* d = gtk_message_dialog_new(GTK_WINDOW(g_win), GTK_DIALOG_MODAL, type, GTK_BUTTONS_OK, "%s", U8(text).c_str());
    gtk_window_set_title(GTK_WINDOW(d), APP_TITLE);
    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (g_area) gtk_widget_grab_focus(g_area);
}

// ------------------------------------------------------------------ placement
/**
 * @brief  Collect the work areas of all monitors, in screen coordinates.
 *
 * @return One rectangle per monitor.
 */
static std::vector<RECT> MonitorAreas()
{
    std::vector<RECT> v;
    GdkDisplay* d = gdk_display_get_default();
    int n = d ? gdk_display_get_n_monitors(d) : 0;
    for (int i = 0; i < n; i++) {
        GdkRectangle wa;
        gdk_monitor_get_workarea(gdk_display_get_monitor(d, i), &wa);
        RECT r = { wa.x, wa.y, wa.x + wa.width, wa.y + wa.height };
        v.push_back(r);
    }
    return v;
}

/**
 * @brief  Work out where the window should open from the saved placement.
 *
 * If the check is enabled (Settings::centerOffscreen) and the saved position is off-screen
 * (its title bar cannot be reached on any monitor), the window is centered on the nearest
 * monitor instead.  The size is converted from the DPI it was saved at.
 *
 * @param[out] x  Left edge.
 * @param[out] y  Top edge.
 * @param[out] w  Width.
 * @param[out] h  Height.
 * @return true if a placement was saved (otherwise only the default size is returned).
 */
static bool ComputePlacement(int* x, int* y, int* w, int* h)
{
    if (g.winW <= 0 || g.winH <= 0) { *x = *y = 0; *w = 1240; *h = 700; return false; }
    int dpi = g.winDpi > 0 ? g.winDpi : BASE_DPI;
    *w = g.winW * BASE_DPI / dpi;
    *h = g.winH * BASE_DPI / dpi;
    *x = g.winX; *y = g.winY;
    if (g.centerOffscreen) {
        std::vector<RECT> areas = MonitorAreas();
        RECT r = { *x, *y, *x + *w, *y + *h };
        if (!areas.empty() && !IsWindowReachable(r, areas.data(), (int)areas.size(), 32, 100)) {
            int i = NearestAreaIndex(r, areas.data(), (int)areas.size());
            RECT c = CenterInArea(*w, *h, areas[i]);
            *x = c.left; *y = c.top; *w = c.right - c.left; *h = c.bottom - c.top;
        }
    }
    return true;
}

/**
 * @brief  Record the window's normal geometry and maximized state in the settings (called by SaveSettings()).
 *
 * Output: none (void).
 */
void CaptureWindowSettings()
{
    if (!g_win || !g_haveNorm) return;
    g.winX = g_normX; g.winY = g_normY; g.winW = g_normW; g.winH = g_normH;
    g.winDpi = BASE_DPI;
    g.maximized = g_maximized;
}

// ------------------------------------------------------------------ display
/**
 * @brief  Ask for the clock display to be repainted.
 *
 * Output: none (void).
 */
void InvalidateDisplay()
{
    if (g_area) gtk_widget_queue_draw(g_area);
}

/**
 * @brief  The 250 ms tick: start a ping when due, refresh the labels, repaint if the text changed.
 *
 * Output: none (void).
 */
void OnTick()
{
    ULONGLONG now = GetTickCount64();
    if (g.pingEnabled && !g_pingBusy && now >= g_nextPing) StartPing();

    wchar_t t[48]; GmtText(t, 48);
    wchar_t m[48] = L""; if (g.showMet) MetText(m, 48);
    std::wstring cd = CountdownText(now);
    std::wstring st = StatusLabelText();
    static std::wstring lastCd, lastSt;
    if (cd != lastCd || st != lastSt) { lastCd = cd; lastSt = st; SetStatusLabels(st, cd); }

    std::wstring sig = std::wstring(t) + L"|" + m + L"|" + cd + L"|" + st;
    if (sig != g_lastSig) { g_lastSig = sig; InvalidateDisplay(); }
    if (g_fitChanged) { g_fitChanged = false; UpdateSizeControl(); }
}

/**
 * @brief  Timer callback.
 *
 * @return G_SOURCE_CONTINUE (keep the timer running).
 */
static gboolean TickCb(gpointer) { OnTick(); return G_SOURCE_CONTINUE; }

/**
 * @brief  Show or hide the menu bar and the settings panel to match the current mode.
 *
 * Both are hidden in full-screen mode; the panel also follows Settings::showPanel.
 *
 * Output: none (void).
 */
void ApplyLayout()
{
    gtk_widget_set_visible(g_menubar, !g_fullscreen);
    gtk_widget_set_visible(g_panel, PanelShown());
}

/**
 * @brief  Bring every check mark in the menus up to date.
 *
 * Output: none (void).
 */
void UpdateMenuChecks()
{
    bool was = g_updating;
    g_updating = true;
    for (const MenuCheck& c : g_checks) gtk_check_menu_item_set_active(GTK_CHECK_MENU_ITEM(c.item), c.get());
    g_updating = was;
}

// ------------------------------------------------------------------ actions
/**
 * @brief  Switch full-screen mode on or off.
 *
 * The window manager does the work; the result arrives as a window-state event, which
 * hides or restores the menu bar and the settings panel.
 *
 * @param[in] on  true to enter full-screen mode.
 * Output: none (void).
 */
void SetFullScreen(bool on)
{
    if (on == g_fullscreen && !g_fsPending) return;
    g_fsPending = true;
    if (on) gtk_window_fullscreen(GTK_WINDOW(g_win)); else gtk_window_unfullscreen(GTK_WINDOW(g_win));
}

/** Save the settings and tell the user where they went (or that it failed). */
void ActionSave()
{
    if (SaveSettings()) ShowMessage(GTK_MESSAGE_INFO, L"Settings saved to:\n" + g_iniPath);
    else                ShowMessage(GTK_MESSAGE_ERROR, L"Could not write settings to:\n" + g_iniPath);
}

/** Load the settings file and apply it to the window and controls. */
void ActionLoad()
{
    if (!LoadSettings()) { ShowMessage(GTK_MESSAGE_WARNING, L"Settings file not found:\n" + g_iniPath); return; }
    if (!g_fullscreen && !g_maximized) {
        int x, y, w, h;
        if (ComputePlacement(&x, &y, &w, &h)) { gtk_window_resize(GTK_WINDOW(g_win), w, h); gtk_window_move(GTK_WINDOW(g_win), x, y); }
    }
    SyncControlsFromSettings();
    ApplyLayout();
    RestartPingSchedule(0);
    g_lastSig.clear();
    OnTick();
    InvalidateDisplay();
}

/**
 * @brief  Flip an option through its control, which applies it exactly as a click would.
 *
 * @param[in] id  Which option.
 * Output: none (void).
 */
void ToggleOption(OptionId id) { ToggleOptionControl(id); }

/**
 * @brief  Change the MET size by a number of percentage points (within 10-300%).
 *
 * @param[in] delta  Points to add (negative to subtract).
 * Output: none (void).
 */
void ChangeMetScale(int delta)
{
    int v = Clamp(g.metScale + delta, MIN_MET_PCT, MAX_MET_PCT);
    if (v == g.metScale) return;
    g.metScale = v;
    SyncControlsFromSettings();
}

/** Show or hide the settings panel (ignored in full-screen mode, where it stays hidden). */
void ToggleControls()
{
    if (g_fullscreen) return;
    g.showPanel = !g.showPanel;
    ApplyLayout();
    UpdateMenuChecks();
}
/** Toggle "Save Settings on Exit". */
void ToggleAutoSave() { g.saveOnExit = !g.saveOnExit; UpdateMenuChecks(); }
/** Toggle "Center Window if Off-screen at Start-up". */
void ToggleCenter() { g.centerOffscreen = !g.centerOffscreen; UpdateMenuChecks(); }

// ------------------------------------------------------------------ input
/**
 * @brief  Key handler for the main window: the keyboard shortcuts.
 *
 * Runs before the focused widget sees the key.  Shortcuts are ignored while the user is
 * typing in a text box, number box or drop-down list; F1, F11 and Esc work everywhere.
 *
 * @param[in] w   The main window.
 * @param[in] ev  The key event.
 * @return TRUE if the key was used as a shortcut.
 */
static gboolean OnKeyPress(GtkWidget* w, GdkEventKey* ev, gpointer)
{
    guint kv = ev->keyval;
    bool repeat = (kv == g_heldKey);
    g_heldKey = kv;

    if (kv == GDK_KEY_F1)  { if (!repeat) ShowHelp(); return TRUE; }
    if (kv == GDK_KEY_F11) { if (!repeat) SetFullScreen(!g_fullscreen); return TRUE; }
    if (kv == GDK_KEY_Escape && g_fullscreen) { if (!repeat) SetFullScreen(false); return TRUE; }

    GtkWidget* f = gtk_window_get_focus(GTK_WINDOW(w));
    if (f && (GTK_IS_EDITABLE(f) || GTK_IS_COMBO_BOX(f))) return FALSE;
    if (ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK | GDK_SUPER_MASK)) return FALSE;

    switch (gdk_keyval_to_unicode(kv)) {
    case 'o': case 'O': if (!repeat) ToggleControls(); return TRUE;
    case '+': case '=': ChangeMetScale(+5); return TRUE;
    case '-':           ChangeMetScale(-5); return TRUE;
    case 's': case 'S': if (!repeat) ActionSave(); return TRUE;
    case 'l': case 'L': if (!repeat) ActionLoad(); return TRUE;
    case 'p': case 'P': if (!repeat) PingNowClicked(); return TRUE;
    case 'm': case 'M': if (!repeat) ToggleOption(OPT_MET); return TRUE;
    case 'g': case 'G': if (!repeat) ToggleOption(OPT_LOCAL); return TRUE;
    case ':': case ';': if (!repeat) ToggleOption(OPT_SECONDS); return TRUE;
    case 'h': case 'H': case '?': if (!repeat) ShowHelp(); return TRUE;
    }
    return FALSE;
}

/**
 * @brief  Key release: forget the held key (so a new press is not taken for auto-repeat).
 *
 * @param[in] ev  The event.
 * @return TRUE if the event was handled, FALSE to let it continue.
 */
static gboolean OnKeyRelease(GtkWidget*, GdkEventKey* ev, gpointer)
{
    if (ev->keyval == g_heldKey) g_heldKey = 0;
    return FALSE;
}

/**
 * @brief  Mouse wheel: scale the MET display (5 percentage points per notch, 1 with Ctrl).
 *
 * @param[in] ev  The scroll event.
 * @return TRUE if it was used.
 */
static gboolean OnScroll(GtkWidget*, GdkEventScroll* ev, gpointer)
{
    int dir = 0;
    static double acc = 0;
    if (ev->direction == GDK_SCROLL_UP) dir = 1;
    else if (ev->direction == GDK_SCROLL_DOWN) dir = -1;
    else if (ev->direction == GDK_SCROLL_SMOOTH) {
        acc += -ev->delta_y;
        if (acc >= 1) { dir = 1; acc = 0; } else if (acc <= -1) { dir = -1; acc = 0; }
    }
    if (!dir) return FALSE;
    ChangeMetScale(dir * ((ev->state & GDK_CONTROL_MASK) ? 1 : 5));
    return TRUE;
}

/**
 * @brief  A click on the clock takes the keyboard focus, so shortcuts work and text boxes let go.
 *
 * @param[in] w  The window.
 * @return TRUE if the event was handled, FALSE to let it continue.
 */
static gboolean OnAreaPress(GtkWidget* w, GdkEventButton*, gpointer)
{
    gtk_widget_grab_focus(w);
    return FALSE;
}

// ------------------------------------------------------------------ window events
/**
 * @brief  Window-state handler: track full-screen and maximized states.
 *
 * @param[in] ev  The state event.
 * @return FALSE (let other handlers run).
 */
static gboolean OnWindowState(GtkWidget*, GdkEventWindowState* ev, gpointer)
{
    if (ev->changed_mask & GDK_WINDOW_STATE_MAXIMIZED) g_maximized = (ev->new_window_state & GDK_WINDOW_STATE_MAXIMIZED) != 0;
    if (ev->changed_mask & GDK_WINDOW_STATE_FULLSCREEN) {
        g_fullscreen = (ev->new_window_state & GDK_WINDOW_STATE_FULLSCREEN) != 0;
        g_fsPending = false;
        ApplyLayout();
        UpdateMenuChecks();
        gtk_widget_grab_focus(g_area);
        InvalidateDisplay();
    }
    return FALSE;
}

/**
 * @brief  Configure handler: remember the window's normal geometry for saving.
 *
 * @param[in] w  The main window.
 * @return FALSE (let other handlers run).
 */
static gboolean OnConfigure(GtkWidget* w, GdkEventConfigure*, gpointer)
{
    GdkWindow* gw = gtk_widget_get_window(w);
    if (g_fullscreen || g_fsPending || !gw) return FALSE;
    if (gdk_window_get_state(gw) & (GDK_WINDOW_STATE_MAXIMIZED | GDK_WINDOW_STATE_FULLSCREEN)) return FALSE;
    gtk_window_get_position(GTK_WINDOW(w), &g_normX, &g_normY);
    gtk_window_get_size(GTK_WINDOW(w), &g_normW, &g_normH);
    g_haveNorm = true;
    return FALSE;
}

/**
 * @brief  Close request: save the settings if "Save Settings on Exit" is on.
 *
 * @return TRUE if the event was handled, FALSE to let it continue.
 */
static gboolean OnDelete(GtkWidget*, GdkEvent*, gpointer)
{
    if (g.saveOnExit) SaveSettings();
    return FALSE;
}

// ------------------------------------------------------------------ menus
/**
 * @brief  Menu item activated; @p fn is the action to run (ignored while the program updates check marks).
 *
 * @param[in] fn  The action to run (a function pointer).
 * Output: none (void).
 */
static void OnMenuActivate(GtkMenuItem*, gpointer fn)
{
    if (g_updating) return;
    ((void (*)())fn)();
}

/**
 * @brief  Add an item to a menu.
 *
 * @param[in] menu    The menu.
 * @param[in] label   Item text (with an underscore before the mnemonic letter).
 * @param[in] accel   Key to show at the right of the item (0 for none); display only.
 * @param[in] action  Function run when the item is chosen.
 * @param[in] get     For a check item, the function that tells whether it is ticked; NULL for a plain item.
 * Output: none (void).
 */
static void AddItem(GtkWidget* menu, const char* label, guint accel, void (*action)(), bool (*get)())
{
    GtkWidget* item = get ? gtk_check_menu_item_new() : gtk_menu_item_new();
    GtkWidget* lbl = gtk_accel_label_new(label);
    gtk_label_set_use_underline(GTK_LABEL(lbl), TRUE);
    gtk_label_set_xalign(GTK_LABEL(lbl), 0.0f);
    gtk_accel_label_set_accel_widget(GTK_ACCEL_LABEL(lbl), item);
    if (accel) gtk_accel_label_set_accel(GTK_ACCEL_LABEL(lbl), accel, (GdkModifierType)0);
    gtk_container_add(GTK_CONTAINER(item), lbl);
    g_signal_connect(item, "activate", G_CALLBACK(OnMenuActivate), (gpointer)action);
    gtk_menu_shell_append(GTK_MENU_SHELL(menu), item);
    if (get) g_checks.push_back({ item, get });
}

/**
 * @brief  Add a separator to a menu.
 *
 * @param[in] menu  The menu.
 * Output: none (void).
 */
static void AddSep(GtkWidget* menu) { gtk_menu_shell_append(GTK_MENU_SHELL(menu), gtk_separator_menu_item_new()); }

/**
 * @brief  Add a drop-down menu to the menu bar.
 *
 * @param[in] bar  The menu bar.
 * @param[in] title  Menu title (with an underscore before the mnemonic letter).
 * @return The new widget.
 */
static GtkWidget* AddMenu(GtkWidget* bar, const char* title)
{
    GtkWidget* top = gtk_menu_item_new_with_mnemonic(title);
    GtkWidget* menu = gtk_menu_new();
    gtk_menu_item_set_submenu(GTK_MENU_ITEM(top), menu);
    gtk_menu_shell_append(GTK_MENU_SHELL(bar), top);
    return menu;
}

/**
 * @brief  Build the menu bar: File, View and Help.
 *
 * @return The menu bar.
 */
static GtkWidget* BuildMenus()
{
    GtkWidget* bar = gtk_menu_bar_new();
    GtkWidget* file = AddMenu(bar, "_File");
    AddItem(file, "_Save Settings", GDK_KEY_s, ActionSave, NULL);
    AddItem(file, "_Load Settings", GDK_KEY_l, ActionLoad, NULL);
    AddSep(file);
    AddItem(file, "Save Settings on _Exit", 0, ToggleAutoSave, [] { return g.saveOnExit; });
    AddItem(file, "Center Window if _Off-screen at Start-up", 0, ToggleCenter, [] { return g.centerOffscreen; });
    AddSep(file);
    AddItem(file, "E_xit", 0, [] { gtk_window_close(GTK_WINDOW(g_win)); }, NULL);

    GtkWidget* view = AddMenu(bar, "_View");
    AddItem(view, "Se_ttings...", GDK_KEY_o, ToggleControls, [] { return g.showPanel; });
    AddSep(view);
    AddItem(view, "Show _MET", GDK_KEY_m, [] { ToggleOption(OPT_MET); }, [] { return g.showMet; });
    AddItem(view, "Show _Seconds", GDK_KEY_colon, [] { ToggleOption(OPT_SECONDS); }, [] { return g.showSeconds; });
    AddItem(view, "24-_Hour Time", 0, [] { ToggleOption(OPT_24H); }, [] { return g.use24h; });
    AddItem(view, "_Local Time instead of GMT", GDK_KEY_g, [] { ToggleOption(OPT_LOCAL); }, [] { return g.useLocal; });
    AddItem(view, "Auto-_fit to Window", 0, [] { ToggleOption(OPT_AUTOFIT); }, [] { return g.autoFit; });
    AddSep(view);
    AddItem(view, "F_ull Screen", GDK_KEY_F11, [] { SetFullScreen(!g_fullscreen); }, [] { return g_fullscreen; });

    GtkWidget* help = AddMenu(bar, "_Help");
    AddItem(help, "_Keyboard Shortcuts", GDK_KEY_F1, ShowHelp, NULL);
    AddItem(help, "_User's Guide", 0, ShowUserGuide, NULL);
    AddSep(help);
    AddItem(help, "_About PCDServerStatus", 0, ShowAbout, NULL);
    return bar;
}

// ------------------------------------------------------------------ start-up
/**
 * @brief  Find the default settings file: $XDG_CONFIG_HOME/PCDServerStatus/PCDServerStatus.ini.
 *
 * @return The path (UTF-8 converted to a wide string); falls back to ~/.config.
 */
static std::wstring DefaultIniPath()
{
    std::string base;
    const char* x = getenv("XDG_CONFIG_HOME");
    const char* h = getenv("HOME");
    if (x && *x) base = x; else if (h && *h) base = std::string(h) + "/.config"; else base = ".";
    return Utf8ToWide(base + "/PCDServerStatus/PCDServerStatus.ini");
}

/**
 * @brief  Turn a settings file name from the command line into a full path.
 *
 * @param[in] name  File name as typed.
 * @return The absolute path (relative names are taken from the current folder).
 */
static std::wstring FullPathOf(const std::wstring& name)
{
    std::string n = U8(name);
    if (!n.empty() && n[0] == '/') return name;
    char cwd[PATH_MAX];
    if (!getcwd(cwd, sizeof(cwd))) return name;
    return Utf8ToWide(std::string(cwd) + "/" + n);
}

/**
 * @brief  Find the application icon as a PNG file near the program or in the system pixmap folder.
 *
 * @return The path, or an empty string if none is found.
 */
std::string IconFilePath()
{
    char exe[PATH_MAX]; ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    std::vector<std::string> tries;
    if (n > 0) {
        exe[n] = 0;
        std::string dir(exe); dir = dir.substr(0, dir.rfind('/'));
        tries.push_back(dir + "/pcdserverstatus.png");
        tries.push_back(dir + "/../res/pcdserverstatus.png");
        tries.push_back(dir + "/../../res/pcdserverstatus.png");
    }
    tries.push_back("/usr/share/pixmaps/pcdserverstatus.png");
    for (const std::string& t : tries)
        if (g_file_test(t.c_str(), G_FILE_TEST_EXISTS)) return t;
    return "";
}

/**
 * @brief  Set the window icon from the installed icon theme or a nearby PNG file, if one is found.
 *
 * Output: none (void).
 */
static void SetWindowIcon()
{
    gtk_window_set_icon_name(GTK_WINDOW(g_win), "pcdserverstatus");
    if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "pcdserverstatus")) return;
    std::string f = IconFilePath();
    if (!f.empty()) gtk_window_set_icon_from_file(GTK_WINDOW(g_win), f.c_str(), NULL);
}

/**
 * @brief  Program entry: process the command line, then build and run the window.
 *
 * @param[in] argc  Argument count.
 * @param[in] argv  Arguments (UTF-8).
 * @return Process exit code (0 ok, 1 cannot write the settings file, 2 bad command line).
 */
int main(int argc, char** argv)
{
    setlocale(LC_ALL, "");
    g_iniPath = DefaultIniPath();

    std::vector<std::wstring> wargs;
    for (int i = 1; i < argc; i++) wargs.push_back(Utf8ToWide(argv[i]));
    std::vector<wchar_t*> ptrs;
    for (auto& s : wargs) ptrs.push_back(&s[0]);

    CmdOptions cmd;
    std::wstring message; bool isError = false, exitNow = false;
    int rc = BuildStartupSettings((int)ptrs.size(), ptrs.data(), FullPathOf, cmd, message, isError, exitNow);
    if (!message.empty()) ShowTextToUser(message, isError);
    if (exitNow) return rc;

    if (!gtk_init_check(NULL, NULL)) {
        const char* d = getenv("DISPLAY");
        const char* wl = getenv("WAYLAND_DISPLAY");
        fprintf(stderr, "%s: cannot open the display (DISPLAY=%s, WAYLAND_DISPLAY=%s, GDK_BACKEND=%s).\n"
                        "Run it from a terminal inside the desktop session as the logged-in user (not via sudo, su or ssh),\n"
                        "or set DISPLAY (usually :0) and, for sudo/ssh, allow access with xauth/xhost.\n",
                APP_TITLE, d ? d : "(unset)", wl ? wl : "(unset)", getenv("GDK_BACKEND") ? getenv("GDK_BACKEND") : "(unset)");
        return 1;
    }

    g_win = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_title(GTK_WINDOW(g_win), APP_TITLE);
    SetWindowIcon();

    GtkWidget* vbox = gtk_box_new(GTK_ORIENTATION_VERTICAL, 0);
    gtk_container_add(GTK_CONTAINER(g_win), vbox);
    g_menubar = BuildMenus();
    g_area = gtk_drawing_area_new();
    gtk_widget_set_size_request(g_area, 300, 120);
    gtk_widget_set_can_focus(g_area, TRUE);
    gtk_widget_add_events(g_area, GDK_BUTTON_PRESS_MASK);
    g_signal_connect(g_area, "draw", G_CALLBACK(DrawClock), NULL);
    g_signal_connect(g_area, "button-press-event", G_CALLBACK(OnAreaPress), NULL);
    g_panel = BuildPanel();
    gtk_box_pack_start(GTK_BOX(vbox), g_menubar, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), g_area, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(vbox), g_panel, FALSE, FALSE, 0);

    gtk_widget_add_events(g_win, GDK_KEY_RELEASE_MASK | GDK_SCROLL_MASK | GDK_SMOOTH_SCROLL_MASK);
    g_signal_connect(g_win, "key-press-event", G_CALLBACK(OnKeyPress), NULL);
    g_signal_connect(g_win, "key-release-event", G_CALLBACK(OnKeyRelease), NULL);
    g_signal_connect(g_win, "scroll-event", G_CALLBACK(OnScroll), NULL);
    g_signal_connect(g_win, "window-state-event", G_CALLBACK(OnWindowState), NULL);
    g_signal_connect(g_win, "configure-event", G_CALLBACK(OnConfigure), NULL);
    g_signal_connect(g_win, "delete-event", G_CALLBACK(OnDelete), NULL);
    g_signal_connect(g_win, "destroy", G_CALLBACK(gtk_main_quit), NULL);

    // Where the window opens: the saved placement, or the centered nearest monitor if that is off-screen.
    int x, y, w, h;
    bool saved = ComputePlacement(&x, &y, &w, &h);
    gtk_window_set_default_size(GTK_WINDOW(g_win), w, h);
    if (saved) gtk_window_move(GTK_WINDOW(g_win), x, y);
    if (saved && g.maximized) gtk_window_maximize(GTK_WINDOW(g_win));

    gtk_widget_show_all(g_win);
    SyncControlsFromSettings();
    RestartPingSchedule(0);
    g_fullscreen = false;
    if (g.startFullscreen) { g_fsPending = true; gtk_window_fullscreen(GTK_WINDOW(g_win)); }
    ApplyLayout();
    gtk_widget_grab_focus(g_area);
    OnTick();
    g_timeout_add(TIMER_MS, TickCb, NULL);
    gtk_main();
    return 0;
}

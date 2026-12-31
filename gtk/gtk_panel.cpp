/**
 * @file    gtk_panel.cpp
 * @brief   The settings panel (GTK): the Clock, Ping and Mission Elapsed Time groups and the Save / Load row.
 * @ingroup mod_gtk
 *
 * The widgets read and write the shared Settings structure (core/settings.h).  While the
 * program itself updates the widgets (SyncControlsFromSettings()), g_updating is set so
 * that their signal handlers do not treat the change as user input.
 */
#include "app.h"
#include "pingstate.h"
#include "timefmt.h"
#include "address.h"

static GtkWidget* g_font = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_size = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_autoFit = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_seconds = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_h12 = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_h24 = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_local = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_startFs = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_textBtn = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_sepBtn = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_bgBtn = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_onBtn = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_offBtn = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_pingEn = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_addr = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_interval = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_pingNow = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_showMet = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_launch = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_metScale = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_gmtAdj = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_statusLbl = NULL;   ///< Settings-panel control (see BuildPanel()).
static GtkWidget* g_countLbl = NULL;   ///< Settings-panel control (see BuildPanel()).

/// Identifies which color a color button edits.
enum ColorId { COL_TEXT, COL_SEP, COL_BG, COL_ON, COL_OFF };

/**
 * @brief  Get a pointer to the Settings member that holds a color.
 *
 * @param[in] id  Which color.
 * @return Pointer to the COLORREF in the global settings.
 */
static COLORREF* ColorRef(ColorId id)
{
    switch (id) {
    case COL_TEXT: return &g.textColor;
    case COL_SEP:  return &g.sepColor;
    case COL_BG:   return &g.bgColor;
    case COL_ON:   return &g.onColor;
    default:       return &g.offColor;
    }
}

/**
 * @brief  Convert a COLORREF to a GdkRGBA.
 *
 * @param[in] c  The color.
 * @return The same color for GTK.
 */
static GdkRGBA ToRgba(COLORREF c)
{
    GdkRGBA r = { GetRValue(c) / 255.0, GetGValue(c) / 255.0, GetBValue(c) / 255.0, 1.0 };
    return r;
}

/**
 * @brief  Convert a GdkRGBA to a COLORREF.
 *
 * @param[in] r  The color from GTK.
 * @return The same color as a COLORREF.
 */
static COLORREF FromRgba(const GdkRGBA& r)
{
    return RGB((int)(r.red * 255 + 0.5), (int)(r.green * 255 + 0.5), (int)(r.blue * 255 + 0.5));
}

/**
 * @brief  Enable or disable controls that depend on other settings.
 *
 * The font size is disabled while auto-fit is on, and "Ping now" while ping is off.
 *
 * Output: none (void).
 */
static void UpdateEnables()
{
    gtk_widget_set_sensitive(g_size, !g.autoFit);
    gtk_widget_set_sensitive(g_pingNow, g.pingEnabled);
}

/**
 * @brief  Show the launch time in the launch entry (and clear any error mark).
 *
 * Output: none (void).
 */
static void SetLaunchControl()
{
    wchar_t t[32]; FormatLaunchTime(g.launch, t, 32);
    gtk_entry_set_text(GTK_ENTRY(g_launch), U8(t).c_str());
    gtk_style_context_remove_class(gtk_widget_get_style_context(g_launch), "error");
}

/**
 * @brief  Bring every control in line with the settings (after a load, a shortcut or a command-line option).
 *
 * Output: none (void).
 */
void SyncControlsFromSettings()
{
    g_updating = true;
    std::string fam = U8(g.fontName);
    GtkComboBoxText* fc = GTK_COMBO_BOX_TEXT(g_font);
    int idx = -1, n = 0;
    GtkTreeModel* m = gtk_combo_box_get_model(GTK_COMBO_BOX(g_font));
    GtkTreeIter it;
    for (gboolean ok = gtk_tree_model_get_iter_first(m, &it); ok; ok = gtk_tree_model_iter_next(m, &it), n++) {
        gchar* s = NULL; gtk_tree_model_get(m, &it, 0, &s, -1);
        if (s && fam == s) idx = n;
        g_free(s);
    }
    if (idx < 0) { gtk_combo_box_text_prepend_text(fc, fam.c_str()); idx = 0; }
    gtk_combo_box_set_active(GTK_COMBO_BOX(g_font), idx);

    gtk_spin_button_set_value(GTK_SPIN_BUTTON(g_size), g.fontSize);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(g_metScale), g.metScale);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(g_gmtAdj), g.gmtAdjust);
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(g_interval), g.intervalSec);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_autoFit), g.autoFit);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_showMet), g.showMet);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_local), g.useLocal);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_startFs), g.startFullscreen);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_seconds), g.showSeconds);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g.use24h ? g_h24 : g_h12), TRUE);
    gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_pingEn), g.pingEnabled);
    gtk_entry_set_text(GTK_ENTRY(g_addr), U8(g.address).c_str());
    SetLaunchControl();
    GdkRGBA c;
    c = ToRgba(g.textColor); gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(g_textBtn), &c);
    c = ToRgba(g.sepColor);  gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(g_sepBtn), &c);
    c = ToRgba(g.bgColor);   gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(g_bgBtn), &c);
    c = ToRgba(g.onColor);   gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(g_onBtn), &c);
    c = ToRgba(g.offColor);  gtk_color_chooser_set_rgba(GTK_COLOR_CHOOSER(g_offBtn), &c);
    UpdateEnables();
    g_updating = false;
    UpdateMenuChecks();
    InvalidateDisplay();
}

/**
 * @brief  Show Settings::fontSize in the size control (after auto-fit or a mouse-wheel change changed it).
 *
 * Output: none (void).
 */
void UpdateSizeControl()
{
    g_updating = true;
    gtk_spin_button_set_value(GTK_SPIN_BUTTON(g_size), g.fontSize);
    g_updating = false;
}

/**
 * @brief  Show the ping status and countdown in the panel.
 *
 * @param[in] status     Status text.
 * @param[in] countdown  Countdown text.
 * Output: none (void).
 */
void SetStatusLabels(const std::wstring& status, const std::wstring& countdown)
{
    gtk_label_set_text(GTK_LABEL(g_statusLbl), U8(status).c_str());
    gtk_label_set_text(GTK_LABEL(g_countLbl), U8(countdown).c_str());
}

/**
 * @brief  Flip an option's control, which applies the change exactly as a click would.
 *
 * Used by the keyboard shortcuts and the View menu.
 *
 * @param[in] id  Which option to toggle.
 * Output: none (void).
 */
void ToggleOptionControl(OptionId id)
{
    switch (id) {
    case OPT_MET:     gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_showMet), !g.showMet); break;
    case OPT_SECONDS: gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_seconds), !g.showSeconds); break;
    case OPT_LOCAL:   gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_local), !g.useLocal); break;
    case OPT_AUTOFIT: gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g_autoFit), !g.autoFit); break;
    case OPT_24H:     gtk_toggle_button_set_active(GTK_TOGGLE_BUTTON(g.use24h ? g_h12 : g_h24), TRUE); break;
    }
}

// ------------------------------------------------------------------ signal handlers
/**
 * @brief  Font family chosen.
 *
 * @param[in] c  The control.
 * Output: none (void).
 */
static void OnFont(GtkComboBox* c, gpointer)
{
    if (g_updating) return;
    gchar* s = gtk_combo_box_text_get_active_text(GTK_COMBO_BOX_TEXT(c));
    if (!s) return;
    std::wstring w = W(s); g_free(s);
    wcsncpy(g.fontName, w.c_str(), LF_FACESIZE - 1); g.fontName[LF_FACESIZE - 1] = 0;
    InvalidateDisplay();
}
/**
 * @brief  GMT size spin button changed.
 *
 * @param[in] s  The control.
 * Output: none (void).
 */
static void OnSize(GtkSpinButton* s, gpointer)
{
    if (g_updating) return;
    g.fontSize = gtk_spin_button_get_value_as_int(s);
    InvalidateDisplay();
}
/**
 * @brief  MET size (percent of GMT size) changed.
 *
 * @param[in] s  The control.
 * Output: none (void).
 */
static void OnMetScale(GtkSpinButton* s, gpointer)
{
    if (g_updating) return;
    g.metScale = gtk_spin_button_get_value_as_int(s);
    InvalidateDisplay();
}
/**
 * @brief  GMT adjustment (seconds) changed.
 *
 * @param[in] s  The control.
 * Output: none (void).
 */
static void OnGmtAdj(GtkSpinButton* s, gpointer)
{
    if (g_updating) return;
    g.gmtAdjust = gtk_spin_button_get_value_as_int(s);
    g_lastSig.clear(); InvalidateDisplay();
}
/**
 * @brief  Ping interval changed.
 *
 * @param[in] s  The control.
 * Output: none (void).
 */
static void OnInterval(GtkSpinButton* s, gpointer)
{
    if (g_updating) return;
    g.intervalSec = gtk_spin_button_get_value_as_int(s);
    if (!g_pingBusy) g_nextPing = GetTickCount64() + (ULONGLONG)g.intervalSec * 1000ULL;
}
/**
 * @brief  One of the check boxes was toggled; @p data is its identity.
 *
 * @param[in] b  The control.
 * @param[in] data  Unused.
 * Output: none (void).
 */
static void OnCheck(GtkToggleButton* b, gpointer data)
{
    if (g_updating) return;
    bool on = gtk_toggle_button_get_active(b);
    switch (GPOINTER_TO_INT(data)) {
    case 0: g.autoFit = on; UpdateEnables(); break;
    case 1: g.showSeconds = on; g_lastSig.clear(); break;
    case 2: g.useLocal = on; g_lastSig.clear(); break;
    case 3: g.startFullscreen = on; break;
    case 4: g.showMet = on; g_lastSig.clear(); break;
    case 5:                                                        // enable ping
        g.pingEnabled = on;
        UpdateEnables();
        RestartPingSchedule(0);
        g_lastSig.clear();
        break;
    }
    UpdateMenuChecks();
    OnTick();
    InvalidateDisplay();
}
/**
 * @brief  The 12-hour / 24-hour radio buttons; @p data is 24 for the 24-hour button.
 *
 * @param[in] b  The control.
 * @param[in] data  Unused.
 * Output: none (void).
 */
static void OnHours(GtkToggleButton* b, gpointer data)
{
    if (g_updating || !gtk_toggle_button_get_active(b)) return;
    g.use24h = GPOINTER_TO_INT(data) == 24;
    g_lastSig.clear();
    UpdateMenuChecks();
    InvalidateDisplay();
}
/**
 * @brief  A color button was used; @p data is the ColorId.
 *
 * @param[in] b  The control.
 * @param[in] data  Unused.
 * Output: none (void).
 */
static void OnColor(GtkColorButton* b, gpointer data)
{
    if (g_updating) return;
    GdkRGBA c; gtk_color_chooser_get_rgba(GTK_COLOR_CHOOSER(b), &c);
    *ColorRef((ColorId)GPOINTER_TO_INT(data)) = FromRgba(c);
    InvalidateDisplay();
}
/**
 * @brief  The host / IPv4 entry was edited: take the new address and ping it shortly afterwards.
 *
 * @param[in] e  The control.
 * Output: none (void).
 */
static void OnAddr(GtkEditable* e, gpointer)
{
    if (g_updating) return;
    wchar_t buf[ADDR_CHARS];
    std::wstring w = W(gtk_entry_get_text(GTK_ENTRY(e)));
    wcsncpy(buf, w.c_str(), ADDR_CHARS - 1); buf[ADDR_CHARS - 1] = 0;
    TrimInPlace(buf);
    if (wcscmp(buf, g.address) != 0) {
        wcscpy(g.address, buf);
        RestartPingSchedule(1500);
    }
}
/**
 * @brief  The launch entry was edited: apply it when it is a valid date and time, otherwise mark it.
 *
 * @param[in] e  The control.
 * Output: none (void).
 */
static void OnLaunch(GtkEditable* e, gpointer)
{
    if (g_updating) return;
    SYSTEMTIME st;
    GtkStyleContext* sc = gtk_widget_get_style_context(GTK_WIDGET(e));
    if (ParseLaunchTime(W(gtk_entry_get_text(GTK_ENTRY(e))).c_str(), &st)) {
        gtk_style_context_remove_class(sc, "error");
        g.launch = st; g.launch.wMilliseconds = 0;
        g_lastSig.clear(); InvalidateDisplay();
    } else {
        gtk_style_context_add_class(sc, "error");
    }
}
/** "Ping now" clicked. */
void PingNowClicked()
{
    if (g.pingEnabled && !g_pingBusy) { g_nextPing = 0; OnTick(); }
}
/**
 * @brief  Button handlers: @p data 0 = Ping now, 1 = Save, 2 = Load.
 *
 * @param[in] data  Unused.
 * Output: none (void).
 */
static void OnButton(GtkButton*, gpointer data)
{
    switch (GPOINTER_TO_INT(data)) {
    case 0: PingNowClicked(); break;
    case 1: ActionSave(); break;
    case 2: ActionLoad(); break;
    }
}

// ------------------------------------------------------------------ construction
/**
 * @brief  @return A left-aligned label.
 *
 * @param[in] text  See the description.
 */
static GtkWidget* Label(const char* text)
{
    GtkWidget* l = gtk_label_new(text);
    gtk_widget_set_halign(l, GTK_ALIGN_START);
    return l;
}

/**
 * @brief  Create a spin button and connect its handler.
 *
 * @param[in] lo       Smallest value.
 * @param[in] hi       Largest value.
 * @param[in] handler  "value-changed" handler.
 * @return The new spin button.
 */
static GtkWidget* Spin(int lo, int hi, GCallback handler)
{
    GtkWidget* s = gtk_spin_button_new_with_range(lo, hi, 1);
    gtk_spin_button_set_numeric(GTK_SPIN_BUTTON(s), TRUE);
    g_signal_connect(s, "value-changed", handler, NULL);
    return s;
}

/**
 * @brief  Create a check box and connect its handler.
 *
 * @param[in] text  Label.
 * @param[in] id    Identity passed to OnCheck().
 * @return The new check button.
 */
static GtkWidget* Check(const char* text, int id)
{
    GtkWidget* c = gtk_check_button_new_with_label(text);
    g_signal_connect(c, "toggled", G_CALLBACK(OnCheck), GINT_TO_POINTER(id));
    return c;
}

/**
 * @brief  Create a color button with a caption in front of it.
 *
 * @param[in]  caption  Text before the color swatch.
 * @param[in]  id       Which color it edits.
 * @param[out] btn      Receives the color button.
 * @return A box holding the caption and the button.
 */
static GtkWidget* ColorRow(const char* caption, ColorId id, GtkWidget** btn)
{
    GtkWidget* box = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    *btn = gtk_color_button_new();
    g_signal_connect(*btn, "color-set", G_CALLBACK(OnColor), GINT_TO_POINTER((int)id));
    gtk_box_pack_start(GTK_BOX(box), Label(caption), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(box), *btn, FALSE, FALSE, 0);
    return box;
}

/**
 * @brief  Create a framed group with a grid inside.
 *
 * @param[in]  title  Group title.
 * @param[out] grid   Receives the grid to fill.
 * @return The frame.
 */
static GtkWidget* Group(const char* title, GtkWidget** grid)
{
    GtkWidget* f = gtk_frame_new(title);
    *grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(*grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(*grid), 10);
    gtk_container_set_border_width(GTK_CONTAINER(*grid), 8);
    gtk_container_add(GTK_CONTAINER(f), *grid);
    return f;
}

/**
 * @brief  Compare two strings for sorting the font list.
 *
 * @return Ordering of @p a and @p b (case-insensitive).
 *
 * @param[in] a  First item.
 * @param[in] b  Second item.
 */
static gint CompareNames(gconstpointer a, gconstpointer b)
{
    return g_ascii_strcasecmp(*(const char* const*)a, *(const char* const*)b);
}

/**
 * @brief  Fill the font combo box with the installed font families.
 *
 * Output: none (void).
 */
static void FillFonts()
{
    PangoFontFamily** fams = NULL; int n = 0;
    pango_font_map_list_families(pango_cairo_font_map_get_default(), &fams, &n);
    std::vector<const char*> names;
    for (int i = 0; i < n; i++) names.push_back(pango_font_family_get_name(fams[i]));
    qsort(names.data(), names.size(), sizeof(char*), (int (*)(const void*, const void*))CompareNames);
    for (const char* s : names) gtk_combo_box_text_append_text(GTK_COMBO_BOX_TEXT(g_font), s);
    g_free(fams);
}

/**
 * @brief  Build the whole settings panel.
 *
 * @return The panel widget, to be packed below the clock display.
 */
GtkWidget* BuildPanel()
{
    GtkWidget *clockG, *pingG, *metG;
    GtkWidget* clockF = Group("Clock", &clockG);
    GtkWidget* pingF  = Group("Ping", &pingG);
    GtkWidget* metF   = Group("Mission Elapsed Time (MET)", &metG);

    // --- Clock
    g_font = gtk_combo_box_text_new();
    FillFonts();
    g_signal_connect(g_font, "changed", G_CALLBACK(OnFont), NULL);
    g_size = Spin(MIN_FONT, MAX_FONT, G_CALLBACK(OnSize));
    g_autoFit = Check("Auto-fit to window", 0);
    g_seconds = Check("Show seconds", 1);
    g_local   = Check("Show local time instead of GMT", 2);
    g_startFs = Check("Start in full screen", 3);
    g_h12 = gtk_radio_button_new_with_label(NULL, "12-hour");
    g_h24 = gtk_radio_button_new_with_label_from_widget(GTK_RADIO_BUTTON(g_h12), "24-hour");
    g_signal_connect(g_h12, "toggled", G_CALLBACK(OnHours), GINT_TO_POINTER(12));
    g_signal_connect(g_h24, "toggled", G_CALLBACK(OnHours), GINT_TO_POINTER(24));
    GtkWidget* hrs = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(hrs), g_h12, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(hrs), g_h24, FALSE, FALSE, 0);
    GtkWidget* szBox = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 6);
    gtk_box_pack_start(GTK_BOX(szBox), Label("GMT size:"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(szBox), g_size, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(szBox), Label("px"), FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(clockG), Label("Font:"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(clockG), g_font, 1, 0, 2, 1);
    gtk_grid_attach(GTK_GRID(clockG), szBox, 3, 0, 2, 1);
    gtk_grid_attach(GTK_GRID(clockG), g_autoFit, 0, 1, 2, 1);
    gtk_grid_attach(GTK_GRID(clockG), ColorRow("Text color:", COL_TEXT, &g_textBtn), 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(clockG), ColorRow("Background:", COL_BG, &g_bgBtn), 3, 1, 2, 1);
    gtk_grid_attach(GTK_GRID(clockG), g_seconds, 0, 2, 1, 1);
    gtk_grid_attach(GTK_GRID(clockG), hrs, 1, 2, 2, 1);
    gtk_grid_attach(GTK_GRID(clockG), ColorRow("Colon color:", COL_SEP, &g_sepBtn), 3, 2, 2, 1);
    gtk_grid_attach(GTK_GRID(clockG), g_local, 0, 3, 3, 1);
    gtk_grid_attach(GTK_GRID(clockG), g_startFs, 3, 3, 2, 1);

    // --- Ping
    g_pingEn = Check("Enable ping", 5);
    g_addr = gtk_entry_new();
    gtk_entry_set_max_length(GTK_ENTRY(g_addr), ADDR_CHARS - 1);
    gtk_entry_set_width_chars(GTK_ENTRY(g_addr), 24);
    g_signal_connect(g_addr, "changed", G_CALLBACK(OnAddr), NULL);
    g_interval = Spin(MIN_INTERVAL, MAX_INTERVAL, G_CALLBACK(OnInterval));
    g_pingNow = gtk_button_new_with_label("Ping now");
    g_signal_connect(g_pingNow, "clicked", G_CALLBACK(OnButton), GINT_TO_POINTER(0));
    gtk_grid_attach(GTK_GRID(pingG), Label("Host / IPv4:"), 0, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(pingG), g_addr, 1, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(pingG), g_pingEn, 2, 0, 1, 1);
    gtk_grid_attach(GTK_GRID(pingG), Label("Interval (sec):"), 0, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(pingG), g_interval, 1, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(pingG), g_pingNow, 2, 1, 1, 1);
    gtk_grid_attach(GTK_GRID(pingG), ColorRow("Online bg:", COL_ON, &g_onBtn), 0, 2, 2, 1);
    gtk_grid_attach(GTK_GRID(pingG), ColorRow("Offline bg:", COL_OFF, &g_offBtn), 2, 2, 1, 1);

    // --- MET
    g_showMet = Check("Show MET", 4);
    g_launch = gtk_entry_new();
    gtk_entry_set_width_chars(GTK_ENTRY(g_launch), 21);
    gtk_entry_set_placeholder_text(GTK_ENTRY(g_launch), "YYYY-MM-DD HH:MM:SS");
    g_signal_connect(g_launch, "changed", G_CALLBACK(OnLaunch), NULL);
    g_metScale = Spin(MIN_MET_PCT, MAX_MET_PCT, G_CALLBACK(OnMetScale));
    g_gmtAdj = Spin(MIN_GMT_ADJ, MAX_GMT_ADJ, G_CALLBACK(OnGmtAdj));
    GtkWidget* metRow = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(metRow), g_showMet, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(metRow), Label("Launch (GMT):"), FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(metRow), g_launch, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(metRow), Label("MET size:"), FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(metRow), g_metScale, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(metRow), Label("% of GMT"), FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(metRow), Label("GMT adj (s):"), FALSE, FALSE, 8);
    gtk_box_pack_start(GTK_BOX(metRow), g_gmtAdj, FALSE, FALSE, 0);
    gtk_grid_attach(GTK_GRID(metG), metRow, 0, 0, 1, 1);

    // --- bottom row
    GtkWidget* save = gtk_button_new_with_label("Save settings");
    GtkWidget* load = gtk_button_new_with_label("Load settings");
    g_signal_connect(save, "clicked", G_CALLBACK(OnButton), GINT_TO_POINTER(1));
    g_signal_connect(load, "clicked", G_CALLBACK(OnButton), GINT_TO_POINTER(2));
    g_statusLbl = Label("Status: ping disabled");
    g_countLbl = Label("Ping disabled");
    GtkWidget* bottom = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 10);
    gtk_box_pack_start(GTK_BOX(bottom), save, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bottom), load, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(bottom), g_statusLbl, FALSE, FALSE, 12);
    gtk_box_pack_end(GTK_BOX(bottom), g_countLbl, FALSE, FALSE, 12);

    GtkWidget* top = gtk_box_new(GTK_ORIENTATION_HORIZONTAL, 8);
    gtk_box_pack_start(GTK_BOX(top), clockF, TRUE, TRUE, 0);
    gtk_box_pack_start(GTK_BOX(top), pingF, TRUE, TRUE, 0);
    GtkWidget* panel = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_set_border_width(GTK_CONTAINER(panel), 8);
    gtk_box_pack_start(GTK_BOX(panel), top, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(panel), metF, FALSE, FALSE, 0);
    gtk_box_pack_start(GTK_BOX(panel), bottom, FALSE, FALSE, 0);
    return panel;
}

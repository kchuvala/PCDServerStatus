/**
 * @file    gtk_help.cpp
 * @brief   The help screen (GTK) listing the keyboard and mouse shortcuts.
 * @ingroup mod_help
 */
#include "app.h"
#include "helptext.h"
#include <unistd.h>
#include <limits.h>
#include <stdlib.h>
#include <vector>

/**
 * @brief  Key handler of the help dialog: Enter, F1, H, h and ? close it (Esc does so already).
 *
 * @param[in] w   The dialog.
 * @param[in] ev  The key event.
 * @return TRUE if the key closed the dialog.
 */
static gboolean OnHelpKey(GtkWidget* w, GdkEventKey* ev, gpointer)
{
    switch (ev->keyval) {
    case GDK_KEY_Return: case GDK_KEY_KP_Enter: case GDK_KEY_F1:
    case GDK_KEY_h: case GDK_KEY_H: case GDK_KEY_question:
        gtk_dialog_response(GTK_DIALOG(w), GTK_RESPONSE_OK);
        return TRUE;
    }
    return FALSE;
}

/**
 * @brief  Show the keyboard and mouse shortcuts in a modal dialog.
 *
 * Output: none (void); returns when the dialog is closed.
 */
void ShowHelp()
{
    GtkWidget* dlg = gtk_dialog_new_with_buttons("Keyboard and Mouse Shortcuts", GTK_WINDOW(g_win),
                                                 (GtkDialogFlags)(GTK_DIALOG_MODAL | GTK_DIALOG_DESTROY_WITH_PARENT),
                                                 "_OK", GTK_RESPONSE_OK, NULL);
    gtk_dialog_set_default_response(GTK_DIALOG(dlg), GTK_RESPONSE_OK);
    GtkWidget* box = gtk_dialog_get_content_area(GTK_DIALOG(dlg));
    GtkWidget* grid = gtk_grid_new();
    gtk_grid_set_row_spacing(GTK_GRID(grid), 6);
    gtk_grid_set_column_spacing(GTK_GRID(grid), 14);
    gtk_container_set_border_width(GTK_CONTAINER(grid), 14);
    int n = 0; const HelpRow* rows = HelpRows(&n);
    for (int i = 0; i < n; i++) {
        GtkWidget* k = gtk_label_new(NULL);
        gchar* m = g_markup_printf_escaped("<b>%s</b>", U8(rows[i].keys).c_str());
        gtk_label_set_markup(GTK_LABEL(k), m); g_free(m);
        GtkWidget* fk = gtk_frame_new(NULL);
        gtk_container_add(GTK_CONTAINER(fk), k);
        gtk_widget_set_size_request(fk, 150, -1);
        GtkWidget* t = gtk_label_new(U8(rows[i].text).c_str());
        gtk_widget_set_halign(t, GTK_ALIGN_START);
        gtk_grid_attach(GTK_GRID(grid), fk, 0, i, 1, 1);
        gtk_grid_attach(GTK_GRID(grid), t, 1, i, 1, 1);
    }
    GtkWidget* note = gtk_label_new("The shortcuts do not apply while you are typing in a text box, a drop-down list\n"
                                    "or a number box. Press Esc, Enter or F1 (or click OK) to close this window.");
    gtk_widget_set_halign(note, GTK_ALIGN_START);
    gtk_grid_attach(GTK_GRID(grid), note, 0, n, 2, 1);
    gtk_box_pack_start(GTK_BOX(box), grid, TRUE, TRUE, 0);
    g_signal_connect(dlg, "key-press-event", G_CALLBACK(OnHelpKey), NULL);
    gtk_widget_show_all(dlg);
    gtk_dialog_run(GTK_DIALOG(dlg));
    gtk_widget_destroy(dlg);
}

/**
 * @brief  Look for the user's guide near the program and in the system documentation folders
 *         (the HTML page first, then the Markdown file).
 *
 * @param[out] tried  Receives the list of paths that were tried (for the error message).
 * @return The path of the guide, or an empty string if it was not found.
 */
static std::string FindUserGuide(std::string& tried)
{
    std::vector<std::string> c;
    const char* names[] = { "users-guide.html", "users-guide.md" };
    char exe[PATH_MAX]; ssize_t n = readlink("/proc/self/exe", exe, sizeof(exe) - 1);
    std::string dir;
    if (n > 0) { exe[n] = 0; dir = exe; dir = dir.substr(0, dir.rfind('/')); }
    for (const char* name : names) {
        if (!dir.empty()) {
            c.push_back(dir + "/" + name);
            c.push_back(dir + "/doc/" + name);
            c.push_back(dir + "/../doc/" + name);
            c.push_back(dir + "/../../doc/" + name);
            c.push_back(dir + "/../share/doc/pcdserverstatus/" + name);
        }
        c.push_back(std::string("/usr/local/share/doc/pcdserverstatus/") + name);
        c.push_back(std::string("/usr/share/doc/pcdserverstatus/") + name);
    }
    for (const std::string& p : c) {
        char* real = realpath(p.c_str(), NULL);
        if (real) { std::string r = real; free(real); return r; }
        tried += "\n  " + p;
    }
    return "";
}

/**
 * @brief  Open the user's guide (users-guide.html, or users-guide.md if there is no HTML page) in the desktop's default application.
 *
 * Output: none (void).
 */
void ShowUserGuide()
{
    std::string tried;
    std::string path = FindUserGuide(tried);
    if (path.empty()) {
        ShowMessage(GTK_MESSAGE_INFO, W("The user's guide (users-guide.html) was not found. Install the package, or keep the file "
                                        "next to the program or in a doc folder beside it.\n\nLooked in:") + W(tried.c_str()));
        return;
    }
    gchar* uri = g_filename_to_uri(path.c_str(), NULL, NULL);
    GError* err = NULL;
    if (!uri || !gtk_show_uri_on_window(GTK_WINDOW(g_win), uri, GDK_CURRENT_TIME, &err)) {
        ShowMessage(GTK_MESSAGE_WARNING, W("Could not open the user's guide:\n") + W(path.c_str()) +
                                         (err ? W("\n\n") + W(err->message) : std::wstring()));
        if (err) g_error_free(err);
    }
    g_free(uri);
}

/**
 * @brief  Show the About box: the program icon, name, version, author and license.
 *
 * Output: none (void).
 */
void ShowAbout()
{
    GtkWidget* d = gtk_about_dialog_new();
    gtk_window_set_transient_for(GTK_WINDOW(d), GTK_WINDOW(g_win));
    gtk_window_set_modal(GTK_WINDOW(d), TRUE);
    gtk_about_dialog_set_program_name(GTK_ABOUT_DIALOG(d), U8(APP_NAME).c_str());
    gtk_about_dialog_set_version(GTK_ABOUT_DIALOG(d), U8(APP_VERSION).c_str());
    gtk_about_dialog_set_comments(GTK_ABOUT_DIALOG(d), ("A large-format GMT clock, Mission Elapsed Time display and ping status monitor.\n\nAuthor: " + U8(APP_AUTHOR)).c_str());
    gtk_about_dialog_set_copyright(GTK_ABOUT_DIALOG(d), ("Copyright (c) 2026 " + U8(APP_AUTHOR)).c_str());
    gtk_about_dialog_set_license_type(GTK_ABOUT_DIALOG(d), GTK_LICENSE_MIT_X11);
    gtk_about_dialog_set_website(GTK_ABOUT_DIALOG(d), U8(APP_WEBSITE).c_str());
    gtk_about_dialog_set_website_label(GTK_ABOUT_DIALOG(d), "Project Home on GitHub");
    std::string au = U8(APP_AUTHOR);
    const char* authors[] = { au.c_str(), NULL };
    gtk_about_dialog_set_authors(GTK_ABOUT_DIALOG(d), authors);

    GdkPixbuf* logo = NULL;
    if (gtk_icon_theme_has_icon(gtk_icon_theme_get_default(), "pcdserverstatus"))
        logo = gtk_icon_theme_load_icon(gtk_icon_theme_get_default(), "pcdserverstatus", 128, (GtkIconLookupFlags)0, NULL);
    if (!logo) { std::string f = IconFilePath(); if (!f.empty()) logo = gdk_pixbuf_new_from_file_at_size(f.c_str(), 128, 128, NULL); }
    if (logo) { gtk_about_dialog_set_logo(GTK_ABOUT_DIALOG(d), logo); g_object_unref(logo); }

    gtk_dialog_run(GTK_DIALOG(d));
    gtk_widget_destroy(d);
    if (g_area) gtk_widget_grab_focus(g_area);
}

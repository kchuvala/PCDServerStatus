/**
 * @file    gtk_help.cpp
 * @brief   The help screen (GTK) listing the keyboard and mouse shortcuts.
 * @ingroup mod_help
 */
#include "app.h"
#include "helptext.h"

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

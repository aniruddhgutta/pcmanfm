/*
 *      location-popup.c
 *
 *      See location-popup.h. The frecency list lives in its own small
 *      KDL file (profile-dir/frecency.kdl, via the same kdl-mini
 *      reader/writer pcmanfm.kdl uses) rather than inside pcmanfm.kdl
 *      itself: it's data the app maintains on its own as you navigate,
 *      not a setting you'd hand-edit, so keeping it out of the config
 *      file you *do* hand-edit keeps that file's purpose clean.
 */
#include "location-popup.h"
#include "pcmanfm.h"
#include "kdl-mini.h"
#include <glib/gi18n.h>
#include <string.h>
#include <stdlib.h>
#include <time.h>
#include <gdk/gdkkeysyms.h>

#define MAX_MATCHES 8

typedef struct { gint64 count; gint64 last_epoch; } FrecencyEntry;

/* path string -> FrecencyEntry*, lazily loaded, kept for the process
 * lifetime (there's only ever one profile open at a time). */
static GHashTable *_frecency = NULL;

static char *frecency_file_path(void)
{
    char *dir = pcmanfm_get_profile_dir(TRUE);
    char *path = g_build_filename(dir, "frecency.kdl", NULL);
    g_free(dir);
    return path;
}

static void frecency_load(void)
{
    char *path;
    GKeyFile *kf;

    if (_frecency)
        return;
    _frecency = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, g_free);
    path = frecency_file_path();
    kf = kdl_file_load(path);
    g_free(path);
    if (!kf)
        return;
    if (g_key_file_has_group(kf, "dirs"))
    {
        gsize n, i;
        char **keys = g_key_file_get_keys(kf, "dirs", &n, NULL);

        for (i = 0; i < n; i++)
        {
            char *val = g_key_file_get_string(kf, "dirs", keys[i], NULL);
            char **parts = val ? g_strsplit(val, ";", 2) : NULL;
            FrecencyEntry *e = g_new0(FrecencyEntry, 1);

            if (parts && parts[0])
                e->count = g_ascii_strtoll(parts[0], NULL, 10);
            if (parts && parts[0] && parts[1])
                e->last_epoch = g_ascii_strtoll(parts[1], NULL, 10);
            g_strfreev(parts);
            g_free(val);
            g_hash_table_insert(_frecency, g_strdup(keys[i]), e);
        }
        g_strfreev(keys);
    }
    g_key_file_free(kf);
}

static void frecency_save(void)
{
    char *path = frecency_file_path();
    GKeyFile *kf = g_key_file_new();
    GHashTableIter it;
    gpointer k, v;

    g_hash_table_iter_init(&it, _frecency);
    while (g_hash_table_iter_next(&it, &k, &v))
    {
        FrecencyEntry *e = v;
        char *val = g_strdup_printf("%" G_GINT64_FORMAT ";%" G_GINT64_FORMAT,
                                    e->count, e->last_epoch);
        g_key_file_set_string(kf, "dirs", (const char *)k, val);
        g_free(val);
    }
    kdl_file_save(kf, path);
    g_key_file_free(kf);
    g_free(path);
}

void location_popup_record_visit(FmPath *path)
{
    char *str;
    FrecencyEntry *e;

    if (!path)
        return;
    frecency_load();
    str = fm_path_to_str(path);
    if (!str)
        return;
    e = g_hash_table_lookup(_frecency, str);
    if (e)
    {
        e->count++;
        e->last_epoch = (gint64)time(NULL);
        g_free(str);
    }
    else
    {
        e = g_new0(FrecencyEntry, 1);
        e->count = 1;
        e->last_epoch = (gint64)time(NULL);
        g_hash_table_insert(_frecency, str, e); /* takes ownership of str */
    }
    frecency_save();
}

/* zoxide's own aging buckets, simplified: a dir visited an hour ago
 * outranks one visited twice as often but a month ago. */
static gdouble frecency_score(const FrecencyEntry *e)
{
    gint64 age = (gint64)time(NULL) - e->last_epoch;
    gdouble weight = (age < 3600) ? 4.0 : (age < 86400) ? 3.0 :
                     (age < 604800) ? 2.0 : 1.0;
    return (gdouble)e->count * weight;
}

typedef struct
{
    GtkWidget *window;
    GtkWidget *entry;
    GtkWidget *listbox;
    FmMainWin *win;
} LocationPopup;

static void popup_close(LocationPopup *lp)
{
    gtk_widget_destroy(lp->window);
    g_free(lp);
}

static void popup_navigate(LocationPopup *lp, const char *path_str)
{
    if (path_str && *path_str)
        fm_main_win_chdir_by_name(lp->win, path_str);
    popup_close(lp);
}

typedef struct { const char *path; gdouble score; } ScoredPath;

static int scored_path_cmp(const void *a, const void *b)
{
    gdouble d = ((const ScoredPath *)b)->score - ((const ScoredPath *)a)->score;
    return (d > 0) - (d < 0);
}

static void populate_matches(LocationPopup *lp, const char *query)
{
    GList *children, *l;
    GArray *matches;
    GHashTableIter it;
    gpointer k, v;
    char *query_ci = query ? g_utf8_casefold(query, -1) : NULL;
    guint i;

    children = gtk_container_get_children(GTK_CONTAINER(lp->listbox));
    for (l = children; l; l = l->next)
        gtk_widget_destroy(GTK_WIDGET(l->data));
    g_list_free(children);

    frecency_load();
    matches = g_array_new(FALSE, FALSE, sizeof(ScoredPath));
    g_hash_table_iter_init(&it, _frecency);
    while (g_hash_table_iter_next(&it, &k, &v))
    {
        const char *path = k;
        FrecencyEntry *e = v;

        if (query_ci && *query_ci)
        {
            char *path_ci = g_utf8_casefold(path, -1);
            gboolean hit = strstr(path_ci, query_ci) != NULL;
            g_free(path_ci);
            if (!hit)
                continue;
        }
        {
            ScoredPath sp = { path, frecency_score(e) };
            g_array_append_val(matches, sp);
        }
    }
    qsort(matches->data, matches->len, sizeof(ScoredPath), scored_path_cmp);

    for (i = 0; i < matches->len && i < MAX_MATCHES; i++)
    {
        ScoredPath *sp = &g_array_index(matches, ScoredPath, i);
        GtkWidget *row = gtk_list_box_row_new();
        GtkWidget *label = gtk_label_new(sp->path);

        gtk_label_set_xalign(GTK_LABEL(label), 0.0);
        gtk_label_set_ellipsize(GTK_LABEL(label), PANGO_ELLIPSIZE_MIDDLE);
        gtk_container_add(GTK_CONTAINER(row), label);
        g_object_set_data_full(G_OBJECT(row), "path", g_strdup(sp->path), g_free);
        gtk_widget_show_all(row);
        gtk_list_box_insert(GTK_LIST_BOX(lp->listbox), row, -1);
    }
    g_array_free(matches, TRUE);
    g_free(query_ci);

    /* Select the top match so a bare Enter has a target. */
    {
        GtkListBoxRow *first = gtk_list_box_get_row_at_index(GTK_LIST_BOX(lp->listbox), 0);
        if (first)
            gtk_list_box_select_row(GTK_LIST_BOX(lp->listbox), first);
    }
}

static void on_popup_entry_changed(GtkEditable *entry, LocationPopup *lp)
{
    populate_matches(lp, gtk_entry_get_text(GTK_ENTRY(entry)));
}

static void on_popup_row_activated(GtkListBox *box, GtkListBoxRow *row, LocationPopup *lp)
{
    const char *path = g_object_get_data(G_OBJECT(row), "path");
    popup_navigate(lp, path);
}

static void on_popup_entry_activate(GtkEntry *entry, LocationPopup *lp)
{
    GtkListBoxRow *sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(lp->listbox));
    const char *text = gtk_entry_get_text(entry);

    if (sel)
        popup_navigate(lp, g_object_get_data(G_OBJECT(sel), "path"));
    else if (text && *text && g_file_test(text, G_FILE_TEST_IS_DIR))
        popup_navigate(lp, text);
    else
        popup_close(lp);
}

static gboolean on_popup_key_press(GtkWidget *widget, GdkEventKey *evt, LocationPopup *lp)
{
    GtkListBoxRow *sel;
    int idx;

    (void)widget;
    switch (evt->keyval)
    {
    case GDK_KEY_Escape:
        popup_close(lp);
        return TRUE;
    case GDK_KEY_Up:
    case GDK_KEY_Down:
        sel = gtk_list_box_get_selected_row(GTK_LIST_BOX(lp->listbox));
        idx = sel ? gtk_list_box_row_get_index(sel) : -1;
        idx += (evt->keyval == GDK_KEY_Down) ? 1 : -1;
        sel = gtk_list_box_get_row_at_index(GTK_LIST_BOX(lp->listbox), idx);
        if (sel)
            gtk_list_box_select_row(GTK_LIST_BOX(lp->listbox), sel);
        return TRUE;
    default:
        return FALSE;
    }
}

static gboolean on_popup_focus_out(GtkWidget *widget, GdkEventFocus *evt, LocationPopup *lp)
{
    (void)widget; (void)evt;
    popup_close(lp);
    return FALSE;
}

/* The popup's own look -- floating, rounded, shadowed -- is independent
 * of pcmanfm's "custom"/"gtk" appearance theme: it should read as a
 * floating overlay either way, not inherit the file-manager window's
 * flat/bordered chrome either way. */
static void ensure_popup_css(void)
{
    static GtkCssProvider *provider = NULL;

    if (provider)
        return;
    provider = gtk_css_provider_new();
    gtk_css_provider_load_from_data(provider,
        "window.location-popup {"
        "  border-radius: 12px;"
        "  padding: 10px;"
        "  box-shadow: 0 10px 36px rgba(0,0,0,0.45);"
        "  border: 1px solid rgba(0,0,0,0.15);"
        "}\n"
        "window.location-popup entry {"
        "  font-size: 15px;"
        "  padding: 8px 10px;"
        "  border-radius: 8px;"
        "}\n"
        "window.location-popup list {"
        "  background: transparent;"
        "  border: none;"
        "}\n"
        "window.location-popup row {"
        "  padding: 5px 10px;"
        "  border-radius: 6px;"
        "}\n",
        -1, NULL);
    gtk_style_context_add_provider_for_screen(gdk_screen_get_default(),
        GTK_STYLE_PROVIDER(provider), GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
}

void location_popup_show(FmMainWin *win)
{
    LocationPopup *lp = g_new0(LocationPopup, 1);
    GtkWidget *box;
    GdkScreen *screen;
    GdkVisual *visual;

    ensure_popup_css();

    lp->win = win;
    lp->window = gtk_window_new(GTK_WINDOW_TOPLEVEL);
    gtk_window_set_type_hint(GTK_WINDOW(lp->window), GDK_WINDOW_TYPE_HINT_DIALOG);
    gtk_window_set_decorated(GTK_WINDOW(lp->window), FALSE);
    gtk_window_set_skip_taskbar_hint(GTK_WINDOW(lp->window), TRUE);
    gtk_window_set_skip_pager_hint(GTK_WINDOW(lp->window), TRUE);
    gtk_window_set_transient_for(GTK_WINDOW(lp->window), GTK_WINDOW(win));
    gtk_window_set_modal(GTK_WINDOW(lp->window), TRUE);
    gtk_window_set_position(GTK_WINDOW(lp->window), GTK_WIN_POS_CENTER_ON_PARENT);
    gtk_window_set_default_size(GTK_WINDOW(lp->window), 480, -1);

    /* An RGBA visual is what lets the rounded corners above actually
     * show as rounded (transparent outside the radius) instead of
     * being clipped square by an opaque backing surface -- falls back
     * to a normal square-cornered popup with no compositor, harmlessly. */
    screen = gtk_widget_get_screen(lp->window);
    visual = gdk_screen_get_rgba_visual(screen);
    if (visual)
        gtk_widget_set_visual(lp->window, visual);
    gtk_widget_set_app_paintable(lp->window, TRUE);
    gtk_style_context_add_class(gtk_widget_get_style_context(lp->window), "location-popup");

    box = gtk_box_new(GTK_ORIENTATION_VERTICAL, 6);
    gtk_container_add(GTK_CONTAINER(lp->window), box);

    lp->entry = gtk_search_entry_new();
    gtk_entry_set_placeholder_text(GTK_ENTRY(lp->entry), _("Jump to a directory..."));
    gtk_box_pack_start(GTK_BOX(box), lp->entry, FALSE, FALSE, 0);

    lp->listbox = gtk_list_box_new();
    gtk_list_box_set_selection_mode(GTK_LIST_BOX(lp->listbox), GTK_SELECTION_BROWSE);
    gtk_box_pack_start(GTK_BOX(box), lp->listbox, TRUE, TRUE, 0);

    g_signal_connect(lp->entry, "changed", G_CALLBACK(on_popup_entry_changed), lp);
    g_signal_connect(lp->entry, "activate", G_CALLBACK(on_popup_entry_activate), lp);
    g_signal_connect(lp->entry, "key-press-event", G_CALLBACK(on_popup_key_press), lp);
    g_signal_connect(lp->listbox, "row-activated", G_CALLBACK(on_popup_row_activated), lp);
    g_signal_connect(lp->window, "focus-out-event", G_CALLBACK(on_popup_focus_out), lp);

    populate_matches(lp, NULL);
    gtk_widget_show_all(lp->window);
    gtk_widget_grab_focus(lp->entry);
}

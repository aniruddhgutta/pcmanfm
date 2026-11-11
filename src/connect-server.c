#include "connect-server.h"

#include <string.h>

#include "main-win.h"

typedef struct
{
    GtkWindow *dlg;
    GtkWidget *ok;
    GtkComboBox *server_type;
    GtkEntry *server_host;
    GtkSpinButton *server_port;
    GtkEntry *server_path;
    GtkToggleButton *user_anonymous;
    GtkToggleButton *user_user;
    GtkEntry *login_entry;
} ConnectDlg;

static char *get_active_combo_scheme(GtkComboBox *combo)
{
    GtkTreeIter iter;
    char *scheme = NULL;

    if (gtk_combo_box_get_active_iter(combo, &iter))
        gtk_tree_model_get(gtk_combo_box_get_model(combo), &iter, 1, &scheme, -1);
    return scheme;
}

static int default_port_for_scheme(const char *scheme)
{
    if (strcmp(scheme, "sftp") == 0)
        return 22;
    if (strcmp(scheme, "ftp") == 0)
        return 21;
    if (strcmp(scheme, "dav") == 0)
        return 80;
    return -1;
}

static const char *strip_scheme_from_host(const char *text, GString *uri,
                                           int *def_port, ConnectDlg *dlg)
{
    const char *tmp = g_strstr_len(text, -1, "://");

    if (tmp == NULL)
        return text;
    if (*def_port == 80 &&
        (g_str_has_prefix(text, "https:") || g_str_has_prefix(text, "davs:")))
    {
        if (gtk_spin_button_get_value(dlg->server_port) != 80.0)
            *def_port = 443;
        g_string_assign(uri, "davs");
    }
    return tmp + 3;
}

static GString *build_connect_uri(ConnectDlg *dlg, char *scheme)
{
    GString *uri;
    int def_port;
    int used_port;
    const char *text;

    uri = g_string_new(scheme);
    def_port = default_port_for_scheme(scheme);
    g_free(scheme);

    text = gtk_entry_get_text(dlg->server_host);
    text = strip_scheme_from_host(text, uri, &def_port, dlg);

    g_string_append(uri, "://");
    if (gtk_toggle_button_get_active(dlg->user_user))
        g_string_append_printf(uri, "%s@", gtk_entry_get_text(dlg->login_entry));
    g_string_append(uri, text);

    used_port = (int)gtk_spin_button_get_value(dlg->server_port);
    if (def_port != used_port)
        g_string_append_printf(uri, ":%d", used_port);

    text = gtk_entry_get_text(dlg->server_path);
    if (text[0] != '/')
        g_string_append_c(uri, '/');
    g_string_append(uri, text);

    return uri;
}

static void open_tab_for_uri(GtkWindow *parent, const char *uri)
{
    FmPath *path = fm_path_new_for_uri(uri);

    if (parent)
        fm_main_win_add_tab(FM_MAIN_WIN(parent), path);
    else
        fm_main_win_add_win(NULL, path);
    fm_path_unref(path);
}

static void on_response(GtkDialog *dialog, gint resp, ConnectDlg *dlg)
{
    GtkWindow *parent = gtk_window_get_transient_for(dlg->dlg);
    char *scheme = NULL;

    if (resp == GTK_RESPONSE_OK)
        scheme = get_active_combo_scheme(dlg->server_type);
    if (scheme)
    {
        GString *uri = build_connect_uri(dlg, scheme);
        open_tab_for_uri(parent, uri->str);
        g_string_free(uri, TRUE);
    }
    gtk_widget_destroy(GTK_WIDGET(dlg->dlg));
    g_slice_free(ConnectDlg, dlg);
    pcmanfm_unref();
}

static void configure_dialog_for_sftp(ConnectDlg *dlg)
{
    gtk_widget_set_sensitive(GTK_WIDGET(dlg->user_anonymous), FALSE);
    gtk_toggle_button_set_active(dlg->user_user, TRUE);
    gtk_entry_set_text(dlg->login_entry, g_get_user_name());
    gtk_spin_button_set_value(dlg->server_port, 22.0);
}

static void configure_dialog_for_ftp(ConnectDlg *dlg)
{
    gtk_widget_set_sensitive(GTK_WIDGET(dlg->user_anonymous), TRUE);
    gtk_toggle_button_set_active(dlg->user_anonymous, TRUE);
    gtk_spin_button_set_value(dlg->server_port, 21.0);
}

static void configure_dialog_for_dav(ConnectDlg *dlg)
{
    gtk_widget_set_sensitive(GTK_WIDGET(dlg->user_anonymous), TRUE);
    gtk_spin_button_set_value(dlg->server_port, 80.0);
}

static void on_server_type(GtkComboBox *box, ConnectDlg *dlg)
{
    GtkTreeIter iter;
    char *scheme;

    if (!gtk_combo_box_get_active_iter(box, &iter))
        return;
    gtk_tree_model_get(gtk_combo_box_get_model(box), &iter, 1, &scheme, -1);
    if (scheme == NULL)
        return;
    if (strcmp(scheme, "sftp") == 0)
        configure_dialog_for_sftp(dlg);
    else if (strcmp(scheme, "ftp") == 0)
        configure_dialog_for_ftp(dlg);
    else if (strcmp(scheme, "dav") == 0)
        configure_dialog_for_dav(dlg);
    g_free(scheme);
}

static gboolean entry_text_is_empty(GtkEntry *entry)
{
    const char *text = gtk_entry_get_text(entry);

    return !text || !text[0];
}

static gboolean server_type_is_selected(ConnectDlg *dlg)
{
    return gtk_combo_box_get_active(dlg->server_type) != -1;
}

static gboolean compute_ok_ready_for_host_or_user_change(ConnectDlg *dlg)
{
    gboolean ready;

    if (entry_text_is_empty(dlg->server_host))
        ready = FALSE;
    else if (!server_type_is_selected(dlg))
        ready = FALSE;
    else if (gtk_toggle_button_get_active(dlg->user_anonymous))
        ready = TRUE;
    else
        ready = !entry_text_is_empty(dlg->login_entry);
    return ready;
}

static void on_server_host(GtkEditable *editable, ConnectDlg *dlg)
{
    gtk_widget_set_sensitive(dlg->ok, compute_ok_ready_for_host_or_user_change(dlg));
}

static void on_user_type(GtkToggleButton *user_anonymous, ConnectDlg *dlg)
{
    gboolean anonymous = gtk_toggle_button_get_active(user_anonymous);

    gtk_widget_set_sensitive(GTK_WIDGET(dlg->login_entry), !anonymous);
    gtk_widget_set_sensitive(dlg->ok, compute_ok_ready_for_host_or_user_change(dlg));
}

static gboolean compute_ok_ready_for_login_change(ConnectDlg *dlg)
{
    gboolean ready;

    if (entry_text_is_empty(dlg->login_entry))
        ready = FALSE;
    else if (!server_type_is_selected(dlg))
        ready = FALSE;
    else
        ready = !entry_text_is_empty(dlg->server_host);
    return ready;
}

static void on_login_entry(GtkEditable *editable, ConnectDlg *dlg)
{
    gtk_widget_set_sensitive(dlg->ok, compute_ok_ready_for_login_change(dlg));
}

static void lookup_dialog_widgets(ConnectDlg *dlg, GtkBuilder *builder)
{
    dlg->dlg = GTK_WINDOW(gtk_builder_get_object(builder, "dlg"));
    dlg->ok = GTK_WIDGET(gtk_builder_get_object(builder, "ok"));
    dlg->server_type = GTK_COMBO_BOX(gtk_builder_get_object(builder, "server_type"));
    dlg->server_host = GTK_ENTRY(gtk_builder_get_object(builder, "server_host"));
    dlg->server_port = GTK_SPIN_BUTTON(gtk_builder_get_object(builder, "server_port"));
    dlg->server_path = GTK_ENTRY(gtk_builder_get_object(builder, "server_path"));
    dlg->user_anonymous = GTK_TOGGLE_BUTTON(gtk_builder_get_object(builder, "user_anonymous"));
    dlg->user_user = GTK_TOGGLE_BUTTON(gtk_builder_get_object(builder, "user_user"));
    dlg->login_entry = GTK_ENTRY(gtk_builder_get_object(builder, "login_entry"));
}

static void connect_dialog_signals(ConnectDlg *dlg)
{
    g_signal_connect(dlg->dlg, "response", G_CALLBACK(on_response), dlg);
    g_signal_connect(dlg->server_type, "changed", G_CALLBACK(on_server_type), dlg);
    g_signal_connect(dlg->server_host, "changed", G_CALLBACK(on_server_host), dlg);
    g_signal_connect(dlg->user_anonymous, "toggled", G_CALLBACK(on_user_type), dlg);
    g_signal_connect(dlg->login_entry, "changed", G_CALLBACK(on_login_entry), dlg);
}

void open_connect_dialog(GtkWindow *parent)
{
    GtkBuilder *builder = gtk_builder_new();
    ConnectDlg *dlg = g_slice_new(ConnectDlg);

    gtk_builder_add_from_file(builder, PACKAGE_UI_DIR "/connect.ui", NULL);
    lookup_dialog_widgets(dlg, builder);
    connect_dialog_signals(dlg);
    gtk_widget_set_sensitive((GtkWidget*)dlg->ok, FALSE);
    g_object_unref(builder);

    pcmanfm_ref();
    if(parent)
        gtk_window_set_transient_for(dlg->dlg, parent);
    gtk_window_present(dlg->dlg);
}

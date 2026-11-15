#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include <gtk/gtk.h>
#include <gdk/gdkx.h>
#include <stdio.h>
#include <glib/gi18n.h>

#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <signal.h>
#include <unistd.h>

#include <libfm-archive/fm-gtk.h>
#include "app-config.h"
#include "main-win.h"
#include "desktop.h"
#include "volume-manager.h"
#include "pref.h"
#include "pcmanfm.h"
#include "single-inst.h"

static int signal_pipe[2] = {-1, -1};
static gboolean daemon_mode = FALSE;
static gboolean first_run = TRUE;
static guint save_config_idle = 0;

static char** files_to_open = NULL;
static int n_files_to_open = 0;
static char* profile = NULL;
static gboolean no_desktop = FALSE;
static gboolean show_desktop = FALSE;
static gboolean desktop_off = FALSE;
static gboolean desktop_running = FALSE;
static gboolean one_screen = FALSE;
static gint show_pref = -1;
static gboolean desktop_pref = FALSE;
static char* set_wallpaper = NULL;
static char* wallpaper_mode = NULL;
static gboolean new_win = FALSE;
#if FM_CHECK_VERSION(1, 0, 2)
static gboolean find_files = FALSE;
#endif
static char* ipc_cwd = NULL;
static char* window_role = NULL;

static int n_pcmanfm_ref = 0;

static GOptionEntry opt_entries[] =
{
    { "profile", 'p', 0, G_OPTION_ARG_STRING, &profile, N_("Name of configuration profile"), N_("PROFILE") },
    { "daemon-mode", 'd', 0, G_OPTION_ARG_NONE, &daemon_mode, N_("Run PCManFM as a daemon"), NULL },
    { "no-desktop", '\0', 0, G_OPTION_ARG_NONE, &no_desktop, N_("No function. Just to be compatible with nautilus"), NULL },

    { "desktop", '\0', 0, G_OPTION_ARG_NONE, &show_desktop, N_("Launch desktop manager"), NULL },
    { "desktop-off", '\0', 0, G_OPTION_ARG_NONE, &desktop_off, N_("Turn off desktop manager if it's running"), NULL },
    { "desktop-pref", '\0', 0, G_OPTION_ARG_NONE, &desktop_pref, N_("Open desktop preference dialog"), NULL },
    { "one-screen", '\0', 0, G_OPTION_ARG_NONE, &one_screen, N_("Use --desktop option only for one screen"), NULL },
    { "set-wallpaper", 'w', 0, G_OPTION_ARG_FILENAME, &set_wallpaper, N_("Set desktop wallpaper from image FILE"), N_("FILE") },
    { "wallpaper-mode", '\0', 0, G_OPTION_ARG_STRING, &wallpaper_mode, N_("Set mode of desktop wallpaper. MODE=(color|stretch|fit|crop|center|tile|screen)"), N_("MODE") },
    { "show-pref", '\0', 0, G_OPTION_ARG_INT, &show_pref, N_("Open Preferences dialog on the page N"), N_("N") },
    { "new-win", 'n', 0, G_OPTION_ARG_NONE, &new_win, N_("Open new window"), NULL },
#if FM_CHECK_VERSION(1, 0, 2)
    { "find-files", 'f', 0, G_OPTION_ARG_NONE, &find_files, N_("Open a Find Files window"), NULL },
#endif
    { "role", '\0', 0, G_OPTION_ARG_STRING, &window_role, N_("Window role for usage by window manager"), N_("ROLE") },
    {G_OPTION_REMAINING, 0, 0, G_OPTION_ARG_FILENAME_ARRAY, &files_to_open, NULL, N_("[FILE1, FILE2,...]")},
    { NULL }
};

static gboolean pcmanfm_run(gint screen_num);

static void unix_signal_handler(int sig_num)
{
    if (write(signal_pipe[1], &sig_num, sizeof(sig_num)) != sizeof(sig_num)) {
        g_critical("cannot bounce the signal, stop");
        exit(2);
    }
}

static gboolean on_unix_signal(GIOChannel* ch, GIOCondition cond, gpointer user_data)
{
    int sig_num;
    GIOStatus status;
    gsize got;

    while(1)
    {
        status = g_io_channel_read_chars(ch, (gchar*)&sig_num, sizeof(sig_num),
                                         &got, NULL);
        if(status == G_IO_STATUS_AGAIN)
        {
            g_debug("got G_IO_STATUS_AGAIN");
            return TRUE;
        }
        if(status != G_IO_STATUS_NORMAL || got != sizeof(sig_num))
        {
            g_debug("signal pipe is broken");
            gtk_main_quit();
            return FALSE;
        }
        g_debug("got signal %d from pipe", sig_num);
        switch(sig_num)
        {
        case SIGTERM:
        default:
            gtk_main_quit();
            return FALSE;
        }
    }
    return TRUE;
}

static void canonicalize_files_to_open(const char* cwd)
{
    int i;

    n_files_to_open = g_strv_length(files_to_open);
    for(i = 0; i < n_files_to_open; ++i)
    {
        char* file = files_to_open[i];
        char* scheme = g_uri_parse_scheme(file);
        g_debug("file: %s", file);
        if(scheme)
        {
            g_free(scheme);
        }
        else
        {
            files_to_open[i] = fm_canonicalize_filename(file, cwd);
            g_free(file);
        }
    }
}

static void single_inst_cb(const char* cwd, int screen_num)
{
    g_free(ipc_cwd);
    ipc_cwd = g_strdup(cwd);

    if(files_to_open)
        canonicalize_files_to_open(cwd);

    pcmanfm_run(screen_num);
}

#if FM_CHECK_VERSION(1, 2, 0)
FM_MODULE_DEFINE_TYPE(tab_page_status, FmTabPageStatusInit, 1)

GList *_tab_page_modules = NULL;

static gboolean fm_module_callback_tab_page_status(const char *name, gpointer init, int ver)
{
    if (((FmTabPageStatusInit*)init)->sel_message == NULL)
        return FALSE;
    if (((FmTabPageStatusInit*)init)->init && !((FmTabPageStatusInit*)init)->init())
        return FALSE;
    _tab_page_modules = g_list_append(_tab_page_modules, init);
    return TRUE;
}
#endif

static void on_config_changed(FmAppConfig *cfg, gpointer _unused)
{
    pcmanfm_save_config(FALSE);
}

/* The single GtkCssProvider pcmanfm's own appearance override lives in,
 * added once at GTK_STYLE_PROVIDER_PRIORITY_APPLICATION (below a user's
 * own ~/.config/gtk-3.0/gtk.css at PRIORITY_USER, but above the theme
 * itself) -- so a "custom" theme overrides the GTK theme's font/colors,
 * and switching back to "gtk" just loads empty CSS, handing control
 * straight back to the system theme with nothing left overridden. */
static GtkCssProvider *_appearance_css = NULL;

static char *_css_escape(const char *s)
{
    /* Config values land in a double-quoted CSS string (the font-family
     * value); escape the two characters that would break out of it. */
    GString *out = g_string_sized_new(strlen(s));
    const char *p;

    for (p = s; *p; p++)
    {
        if (*p == '"' || *p == '\\')
            g_string_append_c(out, '\\');
        g_string_append_c(out, *p);
    }
    return g_string_free(out, FALSE);
}

/* Appends a "<selector> { color: ...; background-color: ...; }" rule
 * for whichever of @fg/@bg are actually set, falling back to
 * @fallback_fg/@fallback_bg (normally cfg->fg_color/bg_color, the
 * whole-window default pair) when an area's own color isn't set.
 * Emits nothing at all if neither resolves to a real value, so a
 * fully-unconfigured area is left completely alone. */
static void _append_color_rule(GString *css, const char *selector,
                               const char *fg, const char *bg,
                               const char *fallback_fg, const char *fallback_bg)
{
    const char *use_fg = (fg && *fg) ? fg : fallback_fg;
    const char *use_bg = (bg && *bg) ? bg : fallback_bg;

    if (!((use_fg && *use_fg) || (use_bg && *use_bg)))
        return;
    g_string_append_printf(css, "%s { ", selector);
    if (use_fg && *use_fg)
        g_string_append_printf(css, "color: %s; ", use_fg);
    if (use_bg && *use_bg)
        /* background-image: none clears a theme's toolbar/menu gradient,
         * which would otherwise paint right over a flat background-color. */
        g_string_append_printf(css, "background-color: %s; background-image: none; ", use_bg);
    g_string_append(css, "}\n");
}

void pcmanfm_apply_appearance(FmAppConfig *cfg)
{
    GdkScreen *screen = gdk_screen_get_default();
    GString *css = g_string_new(NULL);

    if (!_appearance_css)
    {
        _appearance_css = gtk_css_provider_new();
        gtk_style_context_add_provider_for_screen(screen,
            GTK_STYLE_PROVIDER(_appearance_css),
            GTK_STYLE_PROVIDER_PRIORITY_APPLICATION);
    }

    if (cfg->theme && strcmp(cfg->theme, "custom") == 0)
    {
        if (cfg->custom_font && *cfg->custom_font)
        {
            PangoFontDescription *desc = pango_font_description_from_string(cfg->custom_font);
            const char *family = pango_font_description_get_family(desc);
            gint size = pango_font_description_get_size(desc);
            gboolean size_is_abs = pango_font_description_get_size_is_absolute(desc);

            if (family)
            {
                char *esc = _css_escape(family);
                g_string_append_printf(css, "* { font-family: \"%s\"; ", esc);
                g_free(esc);
            }
            else
                g_string_append(css, "* { ");
            if (size > 0)
                g_string_append_printf(css, "font-size: %d%s; ",
                                       size / PANGO_SCALE, size_is_abs ? "px" : "pt");
            g_string_append(css, "}\n");
            pango_font_description_free(desc);
        }

        /* A flatter, Nautilus-like look: strip every border/shadow a
         * theme would normally draw around toolbars, the sidebar, the
         * scrolled file-view area, the path bar entry, pane dividers,
         * tab headers and popup menus -- none of those read as
         * deliberate design in a flat UI, just leftover chrome.
         * Applies whenever "custom" is on, independent of which colors
         * are actually set. */
        g_string_append(css,
            "toolbar, .toolbar, headerbar "
            "{ border: none; box-shadow: none; background-image: none; }\n"
            ".sidebar, .sidebar treeview, treeview.sidebar "
            "{ border: none; box-shadow: none; }\n"
            "menu, .menu, menuitem "
            "{ border: none; box-shadow: none; }\n"
            "scrolledwindow, scrolledwindow.frame, .view "
            "{ border: none; box-shadow: none; }\n"
            "statusbar, statusbar > * "
            "{ border: none; box-shadow: none; }\n"
            "entry, .path-bar entry, pathbar entry "
            "{ border: none; box-shadow: none; background-image: none; }\n"
            "paned > separator "
            "{ border: none; box-shadow: none; background-image: none; }\n"
            "notebook, notebook header, notebook header tab "
            "{ border: none; box-shadow: none; }\n"
            "frame, frame > border "
            "{ border: none; box-shadow: none; }\n");

        _append_color_rule(css, "window, .view", cfg->fg_color, cfg->bg_color, NULL, NULL);
        _append_color_rule(css, ".sidebar, .sidebar treeview, treeview.sidebar",
                           cfg->sidebar_fg_color, cfg->sidebar_bg_color,
                           cfg->fg_color, cfg->bg_color);
        _append_color_rule(css, "toolbar, .toolbar",
                           cfg->toolbar_fg_color, cfg->toolbar_bg_color,
                           cfg->fg_color, cfg->bg_color);
        _append_color_rule(css, "menubar",
                           cfg->menubar_fg_color, cfg->menubar_bg_color,
                           cfg->fg_color, cfg->bg_color);
        _append_color_rule(css, "menu, .menu, menuitem",
                           cfg->menu_fg_color, cfg->menu_bg_color,
                           cfg->fg_color, cfg->bg_color);
        _append_color_rule(css, "statusbar", NULL, NULL, cfg->fg_color, cfg->bg_color);
        /* Selection highlight has no fallback to fg_color/bg_color --
         * unlike every other area, leaving it unset should mean "keep
         * the theme's own selection color", not "recolor it anyway". */
        _append_color_rule(css, "*:selected, row:selected, treeview:selected",
                           cfg->selection_fg_color, cfg->selection_bg_color, NULL, NULL);
    }
    /* theme == "gtk": css stays empty, clearing any previous override. */

    gtk_css_provider_load_from_data(_appearance_css, css->str, css->len, NULL);
    g_string_free(css, TRUE);
}

static void on_appearance_changed(FmAppConfig *cfg, gpointer _unused)
{
    pcmanfm_apply_appearance(cfg);
}

static gboolean init_gtk_and_parse_args(int* argc, char*** argv)
{
    GError* err = NULL;

    if(G_UNLIKELY(!gtk_init_with_args(argc, argv, " ", opt_entries, GETTEXT_PACKAGE, &err)))
    {
        g_printf("%s\n", err->message);
        g_error_free(err);
        return FALSE;
    }
    return TRUE;
}

static void install_unix_signal_handlers(void)
{
    if(pipe(signal_pipe) == 0)
    {
        GIOChannel* ch = g_io_channel_unix_new(signal_pipe[0]);
        g_io_add_watch(ch, G_IO_IN|G_IO_PRI, (GIOFunc)on_unix_signal, NULL);
        g_io_channel_set_encoding(ch, NULL, NULL);
        g_io_channel_unref(ch);

        signal( SIGHUP, unix_signal_handler );
        signal( SIGTERM, unix_signal_handler );
        signal( SIGINT, unix_signal_handler );
    }
}

static FmConfig* init_fm_config(void)
{
    FmConfig* config = fm_app_config_new();

    fm_gtk_init(config);

#if FM_CHECK_VERSION(1, 2, 0)
    fm_modules_add_directory(PACKAGE_MODULES_DIR);
    fm_module_register_tab_page_status();
#endif

#if FM_CHECK_VERSION(1, 0, 2)
#  if !FM_CHECK_VERSION(1, 2, 0)
    gpointer null_model = fm_folder_model_new(NULL, FALSE);
    g_object_unref(null_model);
#  endif
#endif

    fm_app_config_load_from_profile(FM_APP_CONFIG(config), profile);
    g_signal_connect(config, "changed::saved_search", G_CALLBACK(on_config_changed), NULL);
    g_signal_connect(config, "changed::appearance", G_CALLBACK(on_appearance_changed), NULL);
    pcmanfm_apply_appearance(FM_APP_CONFIG(config));

    return config;
}

static void run_gtk_main_loop(void)
{
#if !GTK_CHECK_VERSION(3, 6, 0)
    GDK_THREADS_ENTER();
#endif
    gtk_main();
#if !GTK_CHECK_VERSION(3, 6, 0)
    GDK_THREADS_LEAVE();
#endif
}

static void flush_pending_config_save(void)
{
    if(save_config_idle)
    {
        pcmanfm_save_config(TRUE);
        g_source_remove(save_config_idle);
        save_config_idle = 0;
    }
}

#if FM_CHECK_VERSION(1, 2, 0)
static void finalize_tab_page_status_modules(void)
{
    GList *l;

    for (l = _tab_page_modules; l; l = l->next)
        if (((FmTabPageStatusInit*)l->data)->finalize)
            ((FmTabPageStatusInit*)l->data)->finalize();
    fm_module_unregister_type("tab_page_status");
    g_list_free(_tab_page_modules);
    _tab_page_modules = NULL;
}
#endif

int main(int argc, char** argv)
{
    FmConfig* config;
    SingleInstData inst;

#ifdef ENABLE_NLS
    bindtextdomain ( GETTEXT_PACKAGE, PACKAGE_LOCALE_DIR );
    bind_textdomain_codeset ( GETTEXT_PACKAGE, "UTF-8" );
    textdomain ( GETTEXT_PACKAGE );
#endif

    if(!init_gtk_and_parse_args(&argc, &argv))
        return 1;

    inst.prog_name = "pcmanfm";
    inst.cb = single_inst_cb;
    inst.opt_entries = opt_entries + 3;
    inst.screen_num = gdk_x11_get_default_screen();
    switch(single_inst_init(&inst))
    {
    case SINGLE_INST_CLIENT:
        single_inst_finalize(&inst);
        gdk_notify_startup_complete();
        return 0;
    case SINGLE_INST_ERROR:
        single_inst_finalize(&inst);
        return 1;
    case SINGLE_INST_SERVER: ;
    }

    install_unix_signal_handlers();

    config = init_fm_config();

    if(pcmanfm_run(gdk_screen_get_number(gdk_screen_get_default())))
    {
        first_run = FALSE;
        fm_volume_manager_init();
        run_gtk_main_loop();

        flush_pending_config_save();
        fm_volume_manager_finalize();
    }

#if FM_CHECK_VERSION(1, 2, 0)
    finalize_tab_page_status_modules();
#endif

    single_inst_finalize(&inst);
    fm_gtk_finalize();

    g_object_unref(config);
    return 0;
}

static gboolean reset_options(void)
{
    show_desktop = FALSE;
    desktop_off = FALSE;
    desktop_pref = FALSE;
    one_screen = FALSE;
    g_free(set_wallpaper);
    set_wallpaper = NULL;
    g_free(wallpaper_mode);
    wallpaper_mode = NULL;
    show_pref = -1;
    new_win = FALSE;
#if FM_CHECK_VERSION(1, 0, 2)
    find_files = FALSE;
#endif
    g_free(window_role);
    window_role = NULL;
    g_strfreev(files_to_open);
    files_to_open = NULL;
    return TRUE;
}

static gboolean apply_wallpaper_settings(FmDesktop* desktop)
{
    gboolean wallpaper_changed = FALSE;

    if(set_wallpaper)
    {
        if(gdk_pixbuf_get_file_info(set_wallpaper, NULL, NULL))
        {
            if(desktop->conf.wallpaper)
                g_free(desktop->conf.wallpaper);
            desktop->conf.wallpaper = set_wallpaper;
            if(! wallpaper_mode)
            {
                if(desktop->conf.wallpaper_mode == FM_WP_COLOR)
                    desktop->conf.wallpaper_mode = FM_WP_FIT;
            }
            wallpaper_changed = TRUE;
            set_wallpaper = NULL;
        }
    }

    if(wallpaper_mode)
    {
        FmWallpaperMode mode = fm_app_wallpaper_get_mode_by_name(wallpaper_mode);

        if (mode != (FmWallpaperMode)-1
            && mode != desktop->conf.wallpaper_mode)
        {
            desktop->conf.wallpaper_mode = mode;
            wallpaper_changed = TRUE;
        }
    }

    return wallpaper_changed;
}

static gboolean handle_desktop_mode_command(gint screen_num, gboolean* out_handled)
{
    FmDesktop *desktop = fm_desktop_get(screen_num, 0);

    if(show_desktop)
    {
        if(!desktop_running)
        {
            fm_desktop_manager_init(one_screen ? screen_num : -1);
            desktop_running = TRUE;
        }
        *out_handled = TRUE;
        return reset_options();
    }
    if(desktop_off)
    {
        if(desktop_running)
        {
            desktop_running = FALSE;
            fm_desktop_manager_finalize();
        }
        reset_options();
        *out_handled = TRUE;
        return FALSE;
    }
    if(show_pref > 0)
    {
        fm_edit_preference(GTK_WINDOW(desktop), show_pref - 1);
        *out_handled = TRUE;
        return reset_options();
    }
    if(desktop == NULL)
    {
        if (desktop_pref || wallpaper_mode || set_wallpaper)
        {
            fm_show_error(NULL, NULL, _("Desktop manager is not active."));
            reset_options();
            *out_handled = TRUE;
            return FALSE;
        }
        *out_handled = FALSE;
        return FALSE;
    }
    if(desktop_pref)
    {
        fm_desktop_preference(NULL, desktop);
        *out_handled = TRUE;
        return reset_options();
    }
    if(wallpaper_mode || set_wallpaper)
    {
        if(apply_wallpaper_settings(desktop))
            fm_desktop_wallpaper_changed(desktop);

        reset_options();
        *out_handled = TRUE;
        return FALSE;
    }

    *out_handled = FALSE;
    return FALSE;
}

static GList* build_paths_from_files_to_open(FmMainWin** win_out)
{
    char** filename;
    FmPath* cwd = NULL;
    GList* paths = NULL;

    for(filename=files_to_open; *filename; ++filename)
    {
        FmPath* path;
        if( **filename == '/')
            path = fm_path_new_for_path(*filename);
        else if(strstr(*filename, ":/") )
            path = fm_path_new_for_uri(*filename);
        else if( strcmp(*filename, "~") == 0 )
        {
            path = fm_path_get_home();
            *win_out = fm_main_win_add_win(NULL, path);
            if(new_win && window_role)
                gtk_window_set_role(GTK_WINDOW(*win_out), window_role);
            continue;
        }
        else
        {
            if(G_UNLIKELY(!cwd))
            {
                char* cwd_str = ipc_cwd ? ipc_cwd : g_get_current_dir();
                cwd = fm_path_new_for_str(cwd_str);
                g_free(cwd_str);
            }
            path = fm_path_new_relative(cwd, *filename);
        }
        paths = g_list_append(paths, path);
    }
    if(cwd)
        fm_path_unref(cwd);
    return paths;
}

static void open_current_directory_window(FmMainWin** win_out)
{
    FmPath* path;
    char* cwd = ipc_cwd ? ipc_cwd : g_get_current_dir();
    path = fm_path_new_for_path(cwd);
    *win_out = fm_main_win_add_win(NULL, path);
    if(new_win && window_role)
        gtk_window_set_role(GTK_WINDOW(*win_out), window_role);
    fm_path_unref(path);
    g_free(cwd);
    ipc_cwd = NULL;
}

gboolean pcmanfm_run(gint screen_num)
{
    FmMainWin *win = NULL;
    gboolean ret = TRUE;

    if(!files_to_open)
    {
        gboolean handled = FALSE;
        gboolean result = handle_desktop_mode_command(screen_num, &handled);
        if(handled)
            return result;
    }

    if(files_to_open)
    {
        GList* paths = build_paths_from_files_to_open(&win);
        fm_launch_paths_simple(NULL, NULL, paths, pcmanfm_open_folder, NULL);
        g_list_foreach(paths, (GFunc)fm_path_unref, NULL);
        g_list_free(paths);
        ret = (n_pcmanfm_ref >= 1);
    }
    else
    {
        if(first_run && daemon_mode)
        {
            pcmanfm_ref();
        }
#if FM_CHECK_VERSION(1, 0, 2)
        else if (G_LIKELY(!find_files || n_pcmanfm_ref < 1))
#else
        else
#endif
        {
            open_current_directory_window(&win);
        }
    }

#if FM_CHECK_VERSION(1, 0, 2)
    if (ret && find_files)
        fm_launch_search_simple(GTK_WINDOW(win), NULL, NULL,
                                pcmanfm_open_folder, NULL);
#endif
    reset_options();
    return ret;
}

void pcmanfm_ref()
{
    ++n_pcmanfm_ref;
}

void pcmanfm_unref()
{
    --n_pcmanfm_ref;
    if( 0 == n_pcmanfm_ref )
        gtk_main_quit();
}

static void move_window_to_desktop(FmMainWin* win, FmDesktop* desktop)
{
    GdkScreen* screen = gtk_widget_get_screen(GTK_WIDGET(desktop));
    Atom atom;
    char* atom_name = "_NET_WM_DESKTOP";
    XClientMessageEvent xev;

    gtk_window_set_screen(GTK_WINDOW(win), screen);
    if(!XInternAtoms(gdk_x11_get_default_xdisplay(), &atom_name, 1, False, &atom))
    {
        return;
    }
    xev.type = ClientMessage;
    xev.window = GDK_WINDOW_XID(gtk_widget_get_window(GTK_WIDGET(win)));
    xev.message_type = atom;
    xev.format = 32;
    xev.data.l[0] = desktop->cur_desktop;
    xev.data.l[1] = 0;
    xev.data.l[2] = 0;
    xev.data.l[3] = 0;
    xev.data.l[4] = 0;
    XSendEvent(gdk_x11_get_default_xdisplay(), GDK_ROOT_WINDOW(), False,
               (SubstructureNotifyMask | SubstructureRedirectMask),
               (XEvent *) &xev);
}

gboolean pcmanfm_open_folder(GAppLaunchContext* ctx, GList* folder_infos, gpointer user_data, GError** err)
{
    GList* l = folder_infos;
    gboolean use_new_win = new_win;

    if (!use_new_win && user_data && FM_IS_DESKTOP(user_data))
        use_new_win = app_config->desktop_folder_new_win;
    if(use_new_win)
    {
        FmMainWin *win = fm_main_win_add_win(NULL,
                                fm_file_info_get_path((FmFileInfo*)l->data));
        if(window_role)
            gtk_window_set_role(GTK_WINDOW(win), window_role);
        new_win = FALSE;
        l = l->next;
    }
    for(; l; l=l->next)
    {
        FmFileInfo* fi = (FmFileInfo*)l->data;
        fm_main_win_open_in_last_active(fm_file_info_get_path(fi));
    }
    if(user_data && FM_IS_DESKTOP(user_data))
        move_window_to_desktop(fm_main_win_get_last_active(), user_data);
    return TRUE;
}

static gboolean on_save_config_idle(gpointer user_data)
{
    pcmanfm_save_config(TRUE);
    save_config_idle = 0;
    return FALSE;
}

void pcmanfm_save_config(gboolean immediate)
{
    if(immediate)
    {
        /* fm_config (icon sizes, terminal/archiver commands, single-click,
         * drop behavior, etc.) used to be saved separately here to its own
         * ~/.config/libfm/libfm.conf; that's now folded into the same
         * pcmanfm.kdl fm_app_config_save_profile() writes below (see
         * fm_config_write_to_key_file() in app-config.c), so the whole
         * Preferences dialog ends up in one file and this no longer
         * writes libfm.conf at all. */
        fm_app_config_save_profile(app_config, profile);
    }
    else
    {
        if( 0 == save_config_idle)
            save_config_idle = gdk_threads_add_idle_full(G_PRIORITY_LOW, (GSourceFunc)on_save_config_idle, NULL, NULL);
    }
}

gboolean pcmanfm_can_open_path_in_terminal(FmPath* dir)
{
    GFile *gf;
    char *wd;

    if (fm_path_is_native(dir))
        return TRUE;
    gf = fm_path_to_gfile(dir);
    wd = g_file_get_path(gf);
    g_object_unref(gf);
    g_free(wd);
    return (wd != NULL);
}

static char* path_to_terminal_cwd(FmPath* dir)
{
    char* cwd_str;

    if(fm_path_is_native(dir))
        cwd_str = fm_path_to_str(dir);
    else
    {
        GFile* gf = fm_path_to_gfile(dir);
        cwd_str = g_file_get_path(gf);
        g_object_unref(gf);
    }
    return cwd_str;
}

void pcmanfm_open_folder_in_terminal(GtkWindow* parent, FmPath* dir)
{
#if !FM_CHECK_VERSION(1, 2, 0)
    GAppInfo* app;
    char** argv;
    int argc;
#endif

    if(!fm_config->terminal)
    {
        fm_show_error(parent, NULL, _("Terminal emulator is not set."));
        fm_edit_preference(parent, PREF_ADVANCED);
        return;
    }
#if FM_CHECK_VERSION(1, 2, 0)
    else
    {
#else
    if(!g_shell_parse_argv(fm_config->terminal, &argc, &argv, NULL))
        return;
    app = g_app_info_create_from_commandline(argv[0], NULL, 0, NULL);
    g_strfreev(argv);
    if(app)
    {
        GdkAppLaunchContext* ctx = gdk_app_launch_context_new();
        char* old_cwd = g_get_current_dir();
        const char *old_pwd = g_getenv("PWD");
#endif
        GError* err = NULL;
        char* cwd_str = path_to_terminal_cwd(dir);

#if FM_CHECK_VERSION(1, 2, 0)
        if (!fm_terminal_launch(cwd_str, &err))
#else
        g_setenv("PWD", cwd_str, TRUE);
        gdk_app_launch_context_set_screen(ctx, parent ? gtk_widget_get_screen(GTK_WIDGET(parent)) : gdk_screen_get_default());
        gdk_app_launch_context_set_timestamp(ctx, gtk_get_current_event_time());
        g_chdir(cwd_str);
        g_free(cwd_str);

        if(!g_app_info_launch(app, NULL, G_APP_LAUNCH_CONTEXT(ctx), &err))
#endif
        {
            fm_show_error(parent, NULL, err->message);
            g_error_free(err);
        }
#if FM_CHECK_VERSION(1, 2, 0)
        g_free(cwd_str);
#else
        g_object_unref(ctx);
        g_object_unref(app);

        g_chdir(old_cwd);
        g_free(old_cwd);
        if (old_pwd)
            g_setenv("PWD", old_pwd, TRUE);
        else
            g_unsetenv("PWD");
#endif
    }
}

char* pcmanfm_get_profile_dir(gboolean create)
{
    char* dir = fm_app_config_get_profile_dir(profile);
    if(create)
        g_mkdir_with_parents(dir, 0700);
    return dir;
}

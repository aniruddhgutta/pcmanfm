#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "app-config.h"

#include <libfm-archive/fm-gtk.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "tab-page.h"
#include "kdl-mini.h"
#include <stddef.h>

/* Every appearance color field the "custom" theme can override, as a
 * {kdl key, struct offset} table so the load/write/finalize code below
 * doesn't need a hand-written line per field -- there's a lot of them
 * (sidebar, toolbar, menubar, dropdown/popup menus, selection
 * highlight, on top of the plain fg_color/bg_color fallback pair).
 * "theme" and "font" (custom_font) aren't colors, so they're handled
 * separately in the functions below instead of through this table. */
typedef struct { const char *key; size_t offset; } FmAppearanceColorField;

#define COLOR_FIELD(key, member) { key, offsetof(FmAppConfig, member) }
static const FmAppearanceColorField _appearance_color_fields[] = {
    COLOR_FIELD("fg_color", fg_color),
    COLOR_FIELD("bg_color", bg_color),
    COLOR_FIELD("sidebar_fg_color", sidebar_fg_color),
    COLOR_FIELD("sidebar_bg_color", sidebar_bg_color),
    COLOR_FIELD("toolbar_fg_color", toolbar_fg_color),
    COLOR_FIELD("toolbar_bg_color", toolbar_bg_color),
    COLOR_FIELD("menubar_fg_color", menubar_fg_color),
    COLOR_FIELD("menubar_bg_color", menubar_bg_color),
    COLOR_FIELD("menu_fg_color", menu_fg_color),
    COLOR_FIELD("menu_bg_color", menu_bg_color),
    COLOR_FIELD("selection_fg_color", selection_fg_color),
    COLOR_FIELD("selection_bg_color", selection_bg_color),
};
#define N_APPEARANCE_COLOR_FIELDS \
    (sizeof(_appearance_color_fields) / sizeof(_appearance_color_fields[0]))

static char **fm_appearance_color_field_ptr(FmAppConfig *cfg, size_t offset)
{
    return (char **)((guint8 *)cfg + offset);
}

/* pcmanfm.kdl sync is one-way: the UI writes to it instantly (every
 * setting change saves right away, see on_config_changed() et al in
 * pcmanfm.c), but a hand edit of the file itself only takes effect on
 * the next launch -- there used to be a GFileMonitor making that live
 * too, but watching your own writes back out is an inherently racy
 * thing to get right (GIO doesn't deliver "changed" synchronously, so
 * telling an external edit apart from the tail end of our own save
 * was never fully reliable) for a feature that's a nice-to-have at
 * best, so it's gone. */

/* FmAppConfig (this file's own cfg type) is a direct subclass of the
 * base FmConfig from libfm-archive (see fm-config.h) -- same GObject,
 * base fields and all, so a plain cast is all that's needed to reach
 * them. Preferences dialog settings like icon sizes, the terminal/
 * archiver commands, single-click, drop behavior etc. live in those
 * base fields and were, before this, persisted separately to their own
 * ~/.config/libfm/libfm.conf (ini) via fm_config_save()/
 * fm_config_load_from_file() -- infrastructure meant to be shared by
 * any libfm-archive-based app. Since pcmanfm is the only thing built
 * against this fork's libfm-archive, those settings are folded into
 * the exact same pcmanfm.kdl instead below, so the whole Preferences
 * dialog (not just pcmanfm's own "ui"/"volume"/"autorun" tabs) ends up
 * in one file. fm_config_load_from_key_file() is libfm-archive's own
 * public loader for these fields, reused as-is; the writer below
 * mirrors fm_config_save()'s own field list (fm-config.c) but emits
 * GKeyFile entries instead of hand-written ini text, into the very kf
 * that pcmanfm's own settings are about to be written into. Neither
 * side needed the key names changed: none of these groups/keys clash
 * with pcmanfm's own "config"/"ui" keys. */
static void fm_config_write_to_key_file(GKeyFile *kf, FmConfig *cfg)
{
    const char *drop_action;

    g_key_file_set_boolean(kf, "config", "single_click", cfg->single_click);
    g_key_file_set_boolean(kf, "config", "middle_click", cfg->middle_click);
    g_key_file_set_boolean(kf, "config", "use_trash", cfg->use_trash);
    g_key_file_set_boolean(kf, "config", "confirm_del", cfg->confirm_del);
    g_key_file_set_boolean(kf, "config", "confirm_trash", cfg->confirm_trash);
    g_key_file_set_boolean(kf, "config", "advanced_mode", cfg->advanced_mode);
    g_key_file_set_boolean(kf, "config", "si_unit", cfg->si_unit);
    g_key_file_set_boolean(kf, "config", "force_startup_notify", cfg->force_startup_notify);
    g_key_file_set_boolean(kf, "config", "date_iso_8601", cfg->date_iso_8601);
    g_key_file_set_boolean(kf, "config", "backup_as_hidden", cfg->backup_as_hidden);
    g_key_file_set_boolean(kf, "config", "no_usb_trash", cfg->no_usb_trash);
    g_key_file_set_boolean(kf, "config", "no_child_non_expandable", cfg->no_child_non_expandable);
    g_key_file_set_boolean(kf, "config", "show_full_names", cfg->show_full_names);
    g_key_file_set_boolean(kf, "config", "only_user_templates", cfg->only_user_templates);
    g_key_file_set_boolean(kf, "config", "template_run_app", cfg->template_run_app);
    g_key_file_set_boolean(kf, "config", "template_type_once", cfg->template_type_once);
    g_key_file_set_integer(kf, "config", "auto_selection_delay", cfg->auto_selection_delay);
    switch (cfg->drop_default_action)
    {
    case FM_DND_DEST_DROP_AUTO: drop_action = "auto"; break;
    case FM_DND_DEST_DROP_COPY: drop_action = "copy"; break;
    case FM_DND_DEST_DROP_MOVE: drop_action = "move"; break;
    case FM_DND_DEST_DROP_ASK: drop_action = "ask"; break;
    default: drop_action = NULL; break;
    }
    if (drop_action)
        g_key_file_set_string(kf, "config", "drop_default_action", drop_action);
    g_key_file_set_boolean(kf, "config", "defer_content_test", cfg->defer_content_test);
    g_key_file_set_boolean(kf, "config", "quick_exec", cfg->quick_exec);
#ifdef USE_UDISKS
    g_key_file_set_boolean(kf, "config", "show_internal_volumes", cfg->show_internal_volumes);
#endif
    if (cfg->terminal)
        g_key_file_set_string(kf, "config", "terminal", cfg->terminal);
    if (cfg->archiver)
        g_key_file_set_string(kf, "config", "archiver", cfg->archiver);
    if (cfg->format_cmd)
        g_key_file_set_string(kf, "config", "format_cmd", cfg->format_cmd);
    g_key_file_set_boolean(kf, "config", "thumbnail_local", cfg->thumbnail_local);
    g_key_file_set_integer(kf, "config", "thumbnail_max", cfg->thumbnail_max);
    if (cfg->modules_blacklist)
        g_key_file_set_string_list(kf, "config", "modules_blacklist",
                                   (const char *const *)cfg->modules_blacklist,
                                   g_strv_length(cfg->modules_blacklist));
    if (cfg->modules_whitelist)
        g_key_file_set_string_list(kf, "config", "modules_whitelist",
                                   (const char *const *)cfg->modules_whitelist,
                                   g_strv_length(cfg->modules_whitelist));
    g_key_file_set_boolean(kf, "config", "smart_desktop_autodrop", cfg->smart_desktop_autodrop);

    g_key_file_set_integer(kf, "ui", "big_icon_size", cfg->big_icon_size);
    g_key_file_set_integer(kf, "ui", "small_icon_size", cfg->small_icon_size);
    g_key_file_set_integer(kf, "ui", "pane_icon_size", cfg->pane_icon_size);
    g_key_file_set_integer(kf, "ui", "thumbnail_size", cfg->thumbnail_size);
    g_key_file_set_boolean(kf, "ui", "show_thumbnail", cfg->show_thumbnail);
    g_key_file_set_boolean(kf, "ui", "shadow_hidden", cfg->shadow_hidden);
    if (cfg->list_view_size_units && cfg->list_view_size_units[0])
        cfg->list_view_size_units[1] = '\0';
    if (cfg->list_view_size_units)
        g_key_file_set_string(kf, "ui", "list_view_size_units", cfg->list_view_size_units);
    if (cfg->saved_search)
        g_key_file_set_string(kf, "ui", "saved_search", cfg->saved_search);

    g_key_file_set_boolean(kf, "places", "places_home", cfg->places_home);
    g_key_file_set_boolean(kf, "places", "places_desktop", cfg->places_desktop);
    g_key_file_set_boolean(kf, "places", "places_root", cfg->places_root);
    g_key_file_set_boolean(kf, "places", "places_computer", cfg->places_computer);
    g_key_file_set_boolean(kf, "places", "places_trash", cfg->places_trash);
    g_key_file_set_boolean(kf, "places", "places_applications", cfg->places_applications);
    g_key_file_set_boolean(kf, "places", "places_network", cfg->places_network);
    g_key_file_set_boolean(kf, "places", "places_unmounted", cfg->places_unmounted);
}

#if !FM_CHECK_VERSION(1, 2, 0)
typedef struct
{
    GKeyFile *kf;
    char *group;
    char *filepath;
    gboolean changed;
} FmFolderConfig;

static GKeyFile *fc_cache = NULL;

static gboolean dir_cache_changed = FALSE;

static FmFolderConfig *fm_folder_config_open(FmPath *path)
{
    FmFolderConfig *fc = g_slice_new(FmFolderConfig);
    FmPath *sub_path;

    fc->changed = FALSE;
    sub_path = fm_path_new_child(path, ".directory");
    fc->filepath = fm_path_to_str(sub_path);
    fm_path_unref(sub_path);
    if (g_file_test(fc->filepath, G_FILE_TEST_EXISTS))
    {
        fc->kf = g_key_file_new();
        if (g_key_file_load_from_file(fc->kf, fc->filepath,
                                      G_KEY_FILE_KEEP_COMMENTS | G_KEY_FILE_KEEP_TRANSLATIONS,
                                      NULL) &&
            g_key_file_has_group(fc->kf, "File Manager"))
        {
            fc->group = "File Manager";
            return fc;
        }
        g_key_file_free(fc->kf);
    }
    g_free(fc->filepath);
    fc->filepath = NULL;
    fc->group = fm_path_to_str(path);
    fc->kf = fc_cache;
    return fc;
}

static gboolean fm_folder_config_close(FmFolderConfig *fc, GError **error)
{
    gboolean ret = TRUE;

    if (fc->filepath)
    {
        if (fc->changed)
        {
            char *out;
            gsize len;

            out = g_key_file_to_data(fc->kf, &len, error);
            if (!out || !g_file_set_contents(fc->filepath, out, len, error))
                ret = FALSE;
            g_free(out);
        }
        g_free(fc->filepath);
        g_key_file_free(fc->kf);
    }
    else
    {
        if (fc->changed)
        {
            dir_cache_changed = TRUE;
            pcmanfm_save_config(FALSE);
        }
        g_free(fc->group);
    }

    g_slice_free(FmFolderConfig, fc);
    return ret;
}

static gboolean fm_folder_config_is_empty(FmFolderConfig *fc)
{
    return !g_key_file_has_group(fc->kf, fc->group);
}

static gboolean fm_folder_config_get_integer(FmFolderConfig *fc, const char *key,
                                             gint *val)
{
    return fm_key_file_get_int(fc->kf, fc->group, key, val);
}

static gboolean fm_folder_config_get_boolean(FmFolderConfig *fc, const char *key,
                                             gboolean *val)
{
    return fm_key_file_get_bool(fc->kf, fc->group, key, val);
}

#if FM_CHECK_VERSION(1, 0, 2)
static char *fm_folder_config_get_string(FmFolderConfig *fc, const char *key)
{
    return g_key_file_get_string(fc->kf, fc->group, key, NULL);
}

static char **fm_folder_config_get_string_list(FmFolderConfig *fc,
                                               const char *key, gsize *length)
{
    return g_key_file_get_string_list(fc->kf, fc->group, key, length, NULL);
}

#else
static void fm_folder_config_set_integer(FmFolderConfig *fc, const char *key,
                                         gint val)
{
    fc->changed = TRUE;
    g_key_file_set_integer(fc->kf, fc->group, key, val);
}
#endif

static void fm_folder_config_set_boolean(FmFolderConfig *fc, const char *key,
                                         gboolean val)
{
    fc->changed = TRUE;
    g_key_file_set_boolean(fc->kf, fc->group, key, val);
}

#if FM_CHECK_VERSION(1, 0, 2)
static void fm_folder_config_set_string(FmFolderConfig *fc, const char *key,
                                        const char *string)
{
    fc->changed = TRUE;
    g_key_file_set_string(fc->kf, fc->group, key, string);
}

static void fm_folder_config_set_string_list(FmFolderConfig *fc, const char *key,
                                             const gchar * const list[],
                                             gsize length)
{
    fc->changed = TRUE;
    g_key_file_set_string_list(fc->kf, fc->group, key, list, length);
}

static void fm_folder_config_remove_key(FmFolderConfig *fc, const char *key)
{
    fc->changed = TRUE;
    g_key_file_remove_key(fc->kf, fc->group, key, NULL);
}
#endif

static void fm_folder_config_purge(FmFolderConfig *fc)
{
    fc->changed = TRUE;
    g_key_file_remove_group(fc->kf, fc->group, NULL);
}

static gboolean fm_folder_config_replace_cache_file(const char *path,
                                                     const char *tmp_path,
                                                     const char *backup_path,
                                                     const char *data, gsize len)
{
    if (!g_file_set_contents(tmp_path, data, len, NULL))
    {
        g_warning("cannot save %s", tmp_path);
        return FALSE;
    }

    g_unlink(backup_path);
    if (g_file_test(path, G_FILE_TEST_EXISTS) && g_rename(path, backup_path) != 0)
    {
        g_warning("cannot rename %s to %s", path, backup_path);
        return FALSE;
    }

    if (g_rename(tmp_path, path) != 0)
    {
        g_warning("cannot rename %s to %s", tmp_path, path);
        return FALSE;
    }

    g_unlink(backup_path);
    return TRUE;
}

static void fm_folder_config_save_cache(const char *dir_path)
{
    char *path, *path2, *path3;
    char *out;
    gsize len;

    if (!dir_cache_changed)
        return;

    out = g_key_file_to_data(fc_cache, &len, NULL);
    if (!out)
        return;

    path = g_build_filename(dir_path, "dir-settings.conf", NULL);
    path2 = g_build_filename(dir_path, "dir-settings.tmp", NULL);
    path3 = g_build_filename(dir_path, "dir-settings.backup", NULL);

    if (fm_folder_config_replace_cache_file(path, path2, path3, out, len))
        dir_cache_changed = FALSE;

    g_free(path);
    g_free(path2);
    g_free(path3);
    g_free(out);
}
#endif

#if FM_CHECK_VERSION(1, 0, 2)
static void _parse_sort(GKeyFile *kf, const char *group, FmSortMode *mode,
                        FmFolderModelCol *col)
{
    int tmp_int;
    char **sort;

    sort = g_key_file_get_string_list(kf, group, "sort", NULL, NULL);
    if (sort)
    {
        FmSortMode tmp_mode = 0;
        FmFolderModelCol tmp_col = FM_FOLDER_MODEL_COL_DEFAULT;

        for (tmp_int = 0; sort[tmp_int]; tmp_int++)
        {
            if (tmp_int == 0)
                tmp_col = fm_folder_model_get_col_by_name(sort[tmp_int]);
            else if (strcmp(sort[tmp_int], "ascending") == 0)
                tmp_mode = (tmp_mode & ~FM_SORT_ORDER_MASK) | FM_SORT_ASCENDING;
            else if (strcmp(sort[tmp_int], "descending") == 0)
                tmp_mode = (tmp_mode & ~FM_SORT_ORDER_MASK) | FM_SORT_DESCENDING;
            else if (strcmp(sort[tmp_int], "case") == 0)
                tmp_mode |= FM_SORT_CASE_SENSITIVE;
#if FM_CHECK_VERSION(1, 2, 0)
            else if (strcmp(sort[tmp_int], "mingle") == 0)
                tmp_mode |= FM_SORT_NO_FOLDER_FIRST;
#endif
        }
        *mode = tmp_mode;
        if (tmp_col != FM_FOLDER_MODEL_COL_DEFAULT)
            *col = tmp_col;
        g_strfreev(sort);
        return;
    }
    if(fm_key_file_get_int(kf, group, "sort_type", &tmp_int) &&
       tmp_int == GTK_SORT_DESCENDING)
        *mode = FM_SORT_DESCENDING;
    else
        *mode = FM_SORT_ASCENDING;
    if(fm_key_file_get_int(kf, group, "sort_by", &tmp_int) &&
#if FM_CHECK_VERSION(1, 2, 0)
       fm_folder_model_col_is_valid((guint)tmp_int))
#else
       FM_FOLDER_MODEL_COL_IS_VALID((guint)tmp_int))
#endif
        *col = tmp_int;
}
#else
static void _parse_sort(GKeyFile *kf, const char *group, GtkSortType *mode,
                        int *col)
{
    int tmp_int;

    if(fm_key_file_get_int(kf, group, "sort_type", &tmp_int) &&
       tmp_int == GTK_SORT_DESCENDING)
        *mode = GTK_SORT_DESCENDING;
    else
        *mode = GTK_SORT_ASCENDING;
    if(fm_key_file_get_int(kf, group, "sort_by", &tmp_int) &&
       FM_FOLDER_MODEL_COL_IS_VALID((guint)tmp_int))
        *col = tmp_int;
}
#endif

#if FM_CHECK_VERSION(1, 0, 2)
static void _save_sort(GString *buf, FmSortMode mode, FmFolderModelCol col)
{
    const char *name = fm_folder_model_col_get_name(col);

    if (name == NULL)
        name = fm_folder_model_col_get_name(FM_FOLDER_MODEL_COL_NAME);
    g_string_append_printf(buf, "sort=%s;%s;", name,
                           FM_SORT_IS_ASCENDING(mode) ? "ascending" : "descending");
    if (mode & FM_SORT_CASE_SENSITIVE)
        g_string_append(buf, "case;");
#if FM_CHECK_VERSION(1, 2, 0)
    if (mode & FM_SORT_NO_FOLDER_FIRST)
        g_string_append(buf, "mingle;");
#endif
    g_string_append_c(buf, '\n');
}
#else
static void _save_sort(GString *buf, GtkSortType type, int col)
{
    g_string_append_printf(buf, "sort_type=%d\n", type);
    g_string_append_printf(buf, "sort_by=%d\n", col);
}
#endif

#if FM_CHECK_VERSION(1, 0, 2)
static void _parse_folder_config_sort(FmFolderConfig *fc, FmSortMode *mode,
                                      FmFolderModelCol *by)
{
    int tmp_int;
    char **sort = fm_folder_config_get_string_list(fc, "Sort", NULL);

    if (sort)
    {
        FmSortMode tmp_mode = 0;
        FmFolderModelCol tmp_col = FM_FOLDER_MODEL_COL_DEFAULT;

        for (tmp_int = 0; sort[tmp_int]; tmp_int++)
        {
            if (tmp_int == 0)
                tmp_col = fm_folder_model_get_col_by_name(sort[tmp_int]);
            else if (strcmp(sort[tmp_int], "ascending") == 0)
                tmp_mode = (tmp_mode & ~FM_SORT_ORDER_MASK) | FM_SORT_ASCENDING;
            else if (strcmp(sort[tmp_int], "descending") == 0)
                tmp_mode = (tmp_mode & ~FM_SORT_ORDER_MASK) | FM_SORT_DESCENDING;
            else if (strcmp(sort[tmp_int], "case") == 0)
                tmp_mode |= FM_SORT_CASE_SENSITIVE;
#if FM_CHECK_VERSION(1, 2, 0)
            else if (strcmp(sort[tmp_int], "mingle") == 0)
                tmp_mode |= FM_SORT_NO_FOLDER_FIRST;
#endif
        }
        *mode = tmp_mode;
        if (tmp_col != FM_FOLDER_MODEL_COL_DEFAULT)
            *by = tmp_col;
        g_strfreev(sort);
        return;
    }

    if(fm_folder_config_get_integer(fc, "sort_type", &tmp_int) &&
       tmp_int == GTK_SORT_DESCENDING)
        *mode = FM_SORT_DESCENDING;
    else
        *mode = FM_SORT_ASCENDING;
    if(fm_folder_config_get_integer(fc, "sort_by", &tmp_int) &&
#if FM_CHECK_VERSION(1, 2, 0)
       fm_folder_model_col_is_valid((guint)tmp_int))
#else
       FM_FOLDER_MODEL_COL_IS_VALID((guint)tmp_int))
#endif
        *by = tmp_int;
}
#else
static void _parse_folder_config_sort(FmFolderConfig *fc, GtkSortType *mode, int *by)
{
    int tmp_int;

    if(fm_folder_config_get_integer(fc, "sort_type", &tmp_int) &&
       tmp_int == GTK_SORT_DESCENDING)
        *mode = GTK_SORT_DESCENDING;
    else
        *mode = GTK_SORT_ASCENDING;
    if(fm_folder_config_get_integer(fc, "sort_by", &tmp_int) &&
       FM_FOLDER_MODEL_COL_IS_VALID((guint)tmp_int))
        *by = tmp_int;
}
#endif

#if FM_CHECK_VERSION(1, 0, 2)
static gboolean _parse_config_for_path(FmFolderConfig *fc,
                                       FmSortMode *mode, FmFolderModelCol *by,
#else
static gboolean _parse_config_for_path(FmFolderConfig *fc,
                                       GtkSortType *mode, gint *by,
#endif
                                       FmStandardViewMode *view_mode,
                                       gboolean *show_hidden, char ***columns)
{
    _parse_folder_config_sort(fc, mode, by);
#if FM_CHECK_VERSION(1, 0, 2)
    if (view_mode)
    {
        char *tmp = fm_folder_config_get_string(fc, "ViewMode");

        if (tmp)
        {
            *view_mode = fm_standard_view_mode_from_str(tmp);
            g_free(tmp);
        }
    }
#else
    if (view_mode)
    {
        int tmp_int;

        if (fm_folder_config_get_integer(fc, "ViewMode", &tmp_int) &&
            FM_STANDARD_VIEW_MODE_IS_VALID(tmp_int))
            *view_mode = tmp_int;
    }
#endif
    if (show_hidden)
        fm_folder_config_get_boolean(fc, "ShowHidden", show_hidden);
#if FM_CHECK_VERSION(1, 0, 2)
    if (columns)
        *columns = fm_folder_config_get_string_list(fc, "Columns", NULL);
#endif
    return TRUE;
}


static void fm_app_config_finalize              (GObject *object);

G_DEFINE_TYPE(FmAppConfig, fm_app_config, FM_CONFIG_TYPE);


static void fm_app_config_class_init(FmAppConfigClass *klass)
{
    GObjectClass *g_object_class;
    g_object_class = G_OBJECT_CLASS(klass);
    g_object_class->finalize = fm_app_config_finalize;
}


static void fm_app_config_finalize(GObject *object)
{
    FmAppConfig *cfg;

    g_return_if_fail(object != NULL);
    g_return_if_fail(IS_FM_APP_CONFIG(object));

    cfg = (FmAppConfig*)object;
#if FM_CHECK_VERSION(1, 0, 2)
    g_strfreev(cfg->columns);
#endif
    if (cfg->desktop_section.configured)
    {
      if(cfg->desktop_section.wallpapers_configured > 0)
      {
        int i;

        for(i = 0; i < cfg->desktop_section.wallpapers_configured; i++)
            g_free(cfg->desktop_section.wallpapers[i]);
        g_free(cfg->desktop_section.wallpapers);
      }
      g_free(cfg->desktop_section.wallpaper);
      g_free(cfg->desktop_section.desktop_font);
      g_free(cfg->desktop_section.folder);
    }
    g_hash_table_unref(cfg->autorun_choices);

#if !FM_CHECK_VERSION(1, 2, 0)
    g_key_file_free(fc_cache);
    fc_cache = NULL;
#endif

#if FM_CHECK_VERSION(1, 2, 0)
    g_free(cfg->home_path);
#endif

    g_free(cfg->theme);
    g_free(cfg->custom_font);
    {
        size_t i;
        for (i = 0; i < N_APPEARANCE_COLOR_FIELDS; i++)
            g_free(*fm_appearance_color_field_ptr(cfg, _appearance_color_fields[i].offset));
    }

    G_OBJECT_CLASS(fm_app_config_parent_class)->finalize(object);
}

static void _free_archoice(gpointer data)
{
    FmAutorunChoice *choice = data;

    g_free(choice->last_used);
    g_slice_free(FmAutorunChoice, choice);
}

static void fm_app_config_init_behavior_defaults(FmAppConfig *cfg)
{
    cfg->bm_open_method = FM_OPEN_IN_CURRENT_TAB;
}

static void fm_app_config_init_volume_defaults(FmAppConfig *cfg)
{
    cfg->mount_on_startup = TRUE;
    cfg->mount_removable = TRUE;
    cfg->autorun = TRUE;
}

static void fm_app_config_init_window_defaults(FmAppConfig *cfg)
{
    cfg->win_width = 640;
    cfg->win_height = 480;
    cfg->splitter_pos = 150;
    cfg->max_tab_chars = 32;
    cfg->media_in_new_tab = FALSE;
    cfg->desktop_folder_new_win = FALSE;
    cfg->side_pane_mode = FM_SP_PLACES;
    cfg->show_statusbar = TRUE;
#if FM_CHECK_VERSION(1, 2, 0)
    cfg->home_path = NULL;
    cfg->focus_previous = FALSE;
#endif
    cfg->change_tab_on_drop = TRUE;
    cfg->close_on_unmount = TRUE;
    cfg->maximized = FALSE;
    cfg->pathbar_mode_buttons = FALSE;
}

static void fm_app_config_init_sort_defaults(FmAppConfig *cfg)
{
#if FM_CHECK_VERSION(1, 0, 2)
    cfg->sort_type = FM_SORT_ASCENDING;
    cfg->sort_by = FM_FOLDER_MODEL_COL_NAME;
#if FM_CHECK_VERSION(1, 2, 0)
    cfg->desktop_section.desktop_sort_type = FM_SORT_ASCENDING | FM_SORT_NO_FOLDER_FIRST;
#else
    cfg->desktop_section.desktop_sort_type = FM_SORT_ASCENDING;
#endif
    cfg->desktop_section.desktop_sort_by = FM_FOLDER_MODEL_COL_MTIME;
#else
    cfg->sort_type = GTK_SORT_ASCENDING;
    cfg->sort_by = COL_FILE_NAME;
    cfg->desktop_section.desktop_sort_type = GTK_SORT_ASCENDING;
    cfg->desktop_section.desktop_sort_by = COL_FILE_MTIME;
#endif
}

static void fm_app_config_init_folder_view_defaults(FmAppConfig *cfg)
{
    cfg->view_mode = FM_FV_ICON_VIEW;
    cfg->show_hidden = FALSE;
    fm_app_config_init_sort_defaults(cfg);
}

static void fm_app_config_init_desktop_defaults(FmAppConfig *cfg)
{
    cfg->desktop_section.desktop_fg.red = cfg->desktop_section.desktop_fg.green =
        cfg->desktop_section.desktop_fg.blue = 65535;
    cfg->desktop_section.wallpaper_common = TRUE;
#if FM_CHECK_VERSION(1, 2, 0)
    cfg->desktop_section.show_documents = FALSE;
    cfg->desktop_section.show_trash = TRUE;
    cfg->desktop_section.show_mounts = FALSE;
#endif
    cfg->desktop_section.folder = NULL;
}

static void fm_app_config_init_toolbar_defaults(FmAppConfig *cfg)
{
    cfg->tb.visible = cfg->tb.new_tab = cfg->tb.nav = cfg->tb.home = TRUE;
    cfg->tb.new_win = FALSE;
}

static void fm_app_config_init_appearance_defaults(FmAppConfig *cfg)
{
    /* "gtk" means hands-off: the system theme applies exactly as it
     * would with no override at all. */
    cfg->theme = g_strdup("gtk");
    cfg->custom_font = NULL;
    /* every *_color field is already NULL from g_object_new()'s
     * zero-initialized allocation; nothing else to set here. */
}

static void fm_app_config_init(FmAppConfig *cfg)
{
    /* One-time migration seed: if an old ~/.config/libfm/libfm.conf
     * exists from before fm_config's fields moved into pcmanfm.kdl (see
     * fm_config_write_to_key_file() below), this picks up its values as
     * defaults; fm_app_config_load_from_profile() below then overrides
     * them with whatever pcmanfm.kdl already has. libfm.conf itself is
     * left alone (not deleted) -- it's just never written to again. */
    fm_config_load_from_file((FmConfig*)cfg, NULL);

    fm_app_config_init_behavior_defaults(cfg);
    fm_app_config_init_volume_defaults(cfg);
    fm_app_config_init_window_defaults(cfg);
    fm_app_config_init_folder_view_defaults(cfg);
    fm_app_config_init_desktop_defaults(cfg);
    fm_app_config_init_toolbar_defaults(cfg);
    fm_app_config_init_appearance_defaults(cfg);
    cfg->autorun_choices = g_hash_table_new_full(g_str_hash, g_str_equal,
                                                 g_free, _free_archoice);
}


FmConfig *fm_app_config_new(void)
{
    return (FmConfig*)g_object_new(FM_APP_CONFIG_TYPE, NULL);
}

static void fm_desktop_config_set_defaults(FmDesktopConfig *cfg)
{
    cfg->desktop_fg.red = cfg->desktop_fg.green = cfg->desktop_fg.blue = 65535;
#if FM_CHECK_VERSION(1, 0, 2)
#if FM_CHECK_VERSION(1, 2, 0)
    cfg->desktop_sort_type = FM_SORT_ASCENDING | FM_SORT_NO_FOLDER_FIRST;
#else
    cfg->desktop_sort_type = FM_SORT_ASCENDING;
#endif
    cfg->desktop_sort_by = FM_FOLDER_MODEL_COL_MTIME;
#else
    cfg->desktop_sort_type = GTK_SORT_ASCENDING;
    cfg->desktop_sort_by = COL_FILE_MTIME;
#endif
    cfg->wallpaper_common = TRUE;
#if FM_CHECK_VERSION(1, 2, 0)
    cfg->show_trash = TRUE;
#endif
    cfg->configured = TRUE;
}

static void fm_desktop_config_load_wallpaper_mode(GKeyFile *kf, const char *group,
                                                   FmDesktopConfig *cfg)
{
    char *tmp = g_key_file_get_string(kf, group, "wallpaper_mode", NULL);

    if (!tmp)
        return;

    if (tmp[0] >= '0' && tmp[0] <= '4')
        cfg->wallpaper_mode = tmp[0] - '0';
    else
        cfg->wallpaper_mode = fm_app_wallpaper_get_mode_by_name(tmp);
    if (cfg->wallpaper_mode == (FmWallpaperMode)-1)
        cfg->wallpaper_mode = FM_WP_COLOR;
    g_free(tmp);
}

static void fm_desktop_config_load_wallpapers(GKeyFile *kf, const char *group,
                                              FmDesktopConfig *cfg)
{
    char *tmp;

    if (cfg->wallpapers_configured > 0)
    {
        int i;

        for (i = 0; i < cfg->wallpapers_configured; i++)
            g_free(cfg->wallpapers[i]);
        g_free(cfg->wallpapers);
    }
    g_free(cfg->wallpaper);
    cfg->wallpaper = NULL;
    fm_key_file_get_int(kf, group, "wallpapers_configured", &cfg->wallpapers_configured);
    if (cfg->wallpapers_configured > 0)
    {
        char wpn_buf[32];
        int i;

        cfg->wallpapers = g_malloc(cfg->wallpapers_configured * sizeof(char *));
        for (i = 0; i < cfg->wallpapers_configured; i++)
        {
            snprintf(wpn_buf, sizeof(wpn_buf), "wallpaper%d", i);
            tmp = g_key_file_get_string(kf, group, wpn_buf, NULL);
            cfg->wallpapers[i] = tmp;
        }
    }
    fm_key_file_get_bool(kf, group, "wallpaper_common", &cfg->wallpaper_common);
    if (cfg->wallpaper_common)
    {
        tmp = g_key_file_get_string(kf, group, "wallpaper", NULL);
        if (tmp && tmp[0] == '\0')
        {
            g_free(tmp);
            tmp = NULL;
        }
        g_free(cfg->wallpaper);
        cfg->wallpaper = tmp;
    }
}

static void fm_desktop_config_load_colors(GKeyFile *kf, const char *group,
                                          FmDesktopConfig *cfg)
{
    char *tmp;

    tmp = g_key_file_get_string(kf, group, "desktop_bg", NULL);
    if(tmp)
    {
        gdk_color_parse(tmp, &cfg->desktop_bg);
        g_free(tmp);
    }
    tmp = g_key_file_get_string(kf, group, "desktop_fg", NULL);
    if(tmp)
    {
        gdk_color_parse(tmp, &cfg->desktop_fg);
        g_free(tmp);
    }
    tmp = g_key_file_get_string(kf, group, "desktop_shadow", NULL);
    if(tmp)
    {
        gdk_color_parse(tmp, &cfg->desktop_shadow);
        g_free(tmp);
    }
}

static void fm_desktop_config_load_remaining(GKeyFile *kf, const char *group,
                                             FmDesktopConfig *cfg)
{
    char *tmp;

    tmp = g_key_file_get_string(kf, group, "desktop_font", NULL);
    g_free(cfg->desktop_font);
    cfg->desktop_font = tmp;

    g_free(cfg->folder);
    cfg->folder = g_key_file_get_string(kf, group, "folder", NULL);

    fm_key_file_get_bool(kf, group, "show_wm_menu", &cfg->show_wm_menu);
    _parse_sort(kf, group, &cfg->desktop_sort_type, &cfg->desktop_sort_by);
#if FM_CHECK_VERSION(1, 2, 0)
    fm_key_file_get_bool(kf, group, "show_documents", &cfg->show_documents);
    fm_key_file_get_bool(kf, group, "show_trash", &cfg->show_trash);
    fm_key_file_get_bool(kf, group, "show_mounts", &cfg->show_mounts);
#endif
}

void fm_app_config_load_desktop_config(GKeyFile *kf, const char *group, FmDesktopConfig *cfg)
{
    if (!g_key_file_has_group(kf, group))
        return;

    fm_desktop_config_set_defaults(cfg);
    fm_desktop_config_load_wallpaper_mode(kf, group, cfg);
    fm_desktop_config_load_wallpapers(kf, group, cfg);
    fm_desktop_config_load_colors(kf, group, cfg);
    fm_desktop_config_load_remaining(kf, group, cfg);
}

static void fm_app_config_load_behavior_section(FmAppConfig *cfg, GKeyFile *kf)
{
    fm_key_file_get_int(kf, "config", "bm_open_method", &cfg->bm_open_method);
#if FM_CHECK_VERSION(1, 2, 0)
    g_free(cfg->home_path);
    cfg->home_path = g_key_file_get_string(kf, "config", "home_path", NULL);
#endif
}

static void fm_app_config_load_volume_section(FmAppConfig *cfg, GKeyFile *kf)
{
    fm_key_file_get_bool(kf, "volume", "mount_on_startup", &cfg->mount_on_startup);
    fm_key_file_get_bool(kf, "volume", "mount_removable", &cfg->mount_removable);
    fm_key_file_get_bool(kf, "volume", "autorun", &cfg->autorun);
}

static void fm_app_config_load_window_section(FmAppConfig *cfg, GKeyFile *kf)
{
    fm_key_file_get_bool(kf, "ui", "always_show_tabs", &cfg->always_show_tabs);
    fm_key_file_get_int(kf, "ui", "hide_close_btn", &cfg->hide_close_btn);
    fm_key_file_get_int(kf, "ui", "max_tab_chars", &cfg->max_tab_chars);

    fm_key_file_get_int(kf, "ui", "win_width", &cfg->win_width);
    fm_key_file_get_int(kf, "ui", "win_height", &cfg->win_height);
    fm_key_file_get_bool(kf, "ui", "maximized", &cfg->maximized);

    fm_key_file_get_int(kf, "ui", "splitter_pos", &cfg->splitter_pos);

    fm_key_file_get_bool(kf, "ui", "media_in_new_tab", &cfg->media_in_new_tab);
    fm_key_file_get_bool(kf, "ui", "desktop_folder_new_win", &cfg->desktop_folder_new_win);
    fm_key_file_get_bool(kf, "ui", "change_tab_on_drop", &cfg->change_tab_on_drop);
    fm_key_file_get_bool(kf, "ui", "close_on_unmount", &cfg->close_on_unmount);
#if FM_CHECK_VERSION(1, 2, 0)
    fm_key_file_get_bool(kf, "ui", "focus_previous", &cfg->focus_previous);
#endif
}

static void fm_app_config_load_side_pane_mode(FmAppConfig *cfg, GKeyFile *kf)
{
    int tmp_int;
#if FM_CHECK_VERSION(1, 2, 0)
    char **tmpv;
    int i;

    tmp_int = FM_SP_NONE;
    tmpv = g_key_file_get_string_list(kf, "ui", "side_pane_mode", NULL, NULL);
    if (tmpv)
    {
        for (i = 0; tmpv[i]; i++)
        {
            char *tmp = tmpv[i];

            if (strcmp(tmp, "hidden") == 0)
                tmp_int |= FM_SP_HIDE;
            else
            {
                tmp_int &= ~FM_SP_MODE_MASK;
                if (tmp[0] >= '0' && tmp[0] <= '9')
                    tmp_int |= atoi(tmp);
                else
                    tmp_int |= fm_side_pane_get_mode_by_name(tmp);
            }
        }
        g_strfreev(tmpv);
    }
    if ((tmp_int & FM_SP_MODE_MASK) != FM_SP_NONE)
#else
    if(fm_key_file_get_int(kf, "ui", "side_pane_mode", &tmp_int))
#endif
        cfg->side_pane_mode = (FmSidePaneMode)tmp_int;
}

static void fm_app_config_load_view_mode(FmAppConfig *cfg, GKeyFile *kf)
{
    int tmp_int = 0;
#if FM_CHECK_VERSION(1, 0, 2)
    char *tmp = g_key_file_get_string(kf, "ui", "view_mode", NULL);

    if (tmp)
    {
        if (tmp[0] >= '0' && tmp[0] <= '9')
            tmp_int = atoi(tmp);
        else
            tmp_int = fm_standard_view_mode_from_str(tmp);
        g_free(tmp);
    }
    if (tmp &&
#else
    if(fm_key_file_get_int(kf, "ui", "view_mode", &tmp_int) &&
#endif
       FM_STANDARD_VIEW_MODE_IS_VALID(tmp_int))
        cfg->view_mode = tmp_int;
}

static void fm_app_config_load_folder_view_section(FmAppConfig *cfg, GKeyFile *kf)
{
    fm_app_config_load_view_mode(cfg, kf);
    fm_key_file_get_bool(kf, "ui", "show_hidden", &cfg->show_hidden);
    _parse_sort(kf, "ui", &cfg->sort_type, &cfg->sort_by);
#if FM_CHECK_VERSION(1, 0, 2)
    {
        char **tmpv = g_key_file_get_string_list(kf, "ui", "columns", NULL, NULL);

        if (tmpv)
        {
            g_strfreev(cfg->columns);
            cfg->columns = tmpv;
        }
    }
#endif
}

static void fm_app_config_load_toolbar_section(FmAppConfig *cfg, GKeyFile *kf)
{
    char **tmpv = g_key_file_get_string_list(kf, "ui", "toolbar", NULL, NULL);
    int i;

    if (!tmpv)
        return;

    cfg->tb.visible = TRUE;
    cfg->tb.new_win = cfg->tb.new_tab = cfg->tb.nav = cfg->tb.home = FALSE;
    for (i = 0; tmpv[i]; i++)
    {
        char *tmp = tmpv[i];

        if (cfg->tb.visible && strcmp(tmp, "hidden") == 0)
            cfg->tb.visible = FALSE;
        else if (!cfg->tb.new_win && strcmp(tmp, "newwin") == 0)
            cfg->tb.new_win = TRUE;
        else if (!cfg->tb.new_tab && strcmp(tmp, "newtab") == 0)
            cfg->tb.new_tab = TRUE;
        else if (!cfg->tb.nav && strcmp(tmp, "navigation") == 0)
            cfg->tb.nav = TRUE;
        else if (!cfg->tb.home && strcmp(tmp, "home") == 0)
            cfg->tb.home = TRUE;
    }
    g_strfreev(tmpv);
}

static void fm_app_config_load_autorun_section(FmAppConfig *cfg, GKeyFile *kf)
{
    char **tmpv;
    int i;

    if (!g_key_file_has_group(kf, "autorun"))
        return;

    tmpv = g_key_file_get_keys(kf, "autorun", NULL, NULL);
    for (i = 0; tmpv[i]; i++)
    {
        char *tmp = g_key_file_get_string(kf, "autorun", tmpv[i], NULL);

        if (tmp && tmp[0])
        {
            if (tmp[0] == '*')
                fm_app_config_set_autorun_choice(cfg, tmpv[i],
                                                 tmp[1] ? &tmp[1] : NULL,
                                                 TRUE);
            else
                fm_app_config_set_autorun_choice(cfg, tmpv[i], tmp, FALSE);
        }
        g_free(tmp);
    }
    g_strfreev(tmpv);
}

static void fm_app_config_load_appearance_section(FmAppConfig *cfg, GKeyFile *kf)
{
    char *tmp;

    if (!g_key_file_has_group(kf, "appearance"))
        return;

    tmp = g_key_file_get_string(kf, "appearance", "theme", NULL);
    if (tmp)
    {
        gboolean is_custom = (strcmp(tmp, "custom") == 0);

        g_free(cfg->theme);
        /* only "gtk" and "custom" are meaningful; anything else falls
         * back to "gtk" so a typo never silently applies a half-custom
         * look. */
        cfg->theme = g_strdup(is_custom ? "custom" : "gtk");
        g_free(tmp);
    }

    tmp = g_key_file_get_string(kf, "appearance", "font", NULL);
    if (tmp)
    {
        g_free(cfg->custom_font);
        cfg->custom_font = tmp;
    }

    {
        size_t i;
        for (i = 0; i < N_APPEARANCE_COLOR_FIELDS; i++)
        {
            tmp = g_key_file_get_string(kf, "appearance",
                                        _appearance_color_fields[i].key, NULL);
            if (tmp)
            {
                char **field = fm_appearance_color_field_ptr(cfg, _appearance_color_fields[i].offset);
                g_free(*field);
                *field = tmp;
            }
        }
    }
}

static void fm_app_config_write_appearance_section(GKeyFile *kf, FmAppConfig *cfg)
{
    size_t i;

    g_key_file_set_string(kf, "appearance", "theme", cfg->theme ? cfg->theme : "gtk");
    if (cfg->custom_font)
        g_key_file_set_string(kf, "appearance", "font", cfg->custom_font);
    for (i = 0; i < N_APPEARANCE_COLOR_FIELDS; i++)
    {
        char *value = *fm_appearance_color_field_ptr(cfg, _appearance_color_fields[i].offset);
        if (value)
            g_key_file_set_string(kf, "appearance", _appearance_color_fields[i].key, value);
    }
}

void fm_app_config_load_from_key_file(FmAppConfig* cfg, GKeyFile* kf)
{
    fm_app_config_load_behavior_section(cfg, kf);
    fm_app_config_load_volume_section(cfg, kf);
    fm_app_config_load_desktop_config(kf, "desktop", &cfg->desktop_section);
    fm_app_config_load_window_section(cfg, kf);
    fm_app_config_load_side_pane_mode(cfg, kf);
    fm_app_config_load_folder_view_section(cfg, kf);
    fm_app_config_load_toolbar_section(cfg, kf);
    fm_key_file_get_bool(kf, "ui", "show_statusbar", &cfg->show_statusbar);
    fm_app_config_load_autorun_section(cfg, kf);
    fm_key_file_get_bool(kf, "ui", "pathbar_mode_buttons", &cfg->pathbar_mode_buttons);
    fm_app_config_load_appearance_section(cfg, kf);
}

/* Loads whichever of "<dir_path>/pcmanfm.kdl" or the older
 * "<dir_path>/pcmanfm.conf" (ini, via GKeyFile directly) exists, applying
 * it to @cfg. Returns TRUE if anything was loaded, and if @was_ini is
 * non-NULL, tells the caller which format it came from -- so a caller
 * that cares (the user's own profile) can upgrade it to KDL on the
 * spot. */
static gboolean fm_app_config_load_profile_dir(FmAppConfig *cfg, const char *dir_path,
                                                gboolean *was_ini)
{
    char *path = g_build_filename(dir_path, "pcmanfm.kdl", NULL);
    GKeyFile *kf = kdl_file_load(path);
    gboolean found = FALSE;

    g_free(path);
    if (kf)
    {
        fm_app_config_load_from_key_file(cfg, kf);
        fm_config_load_from_key_file(FM_CONFIG(cfg), kf);
        g_key_file_free(kf);
        if (was_ini)
            *was_ini = FALSE;
        return TRUE;
    }

    path = g_build_filename(dir_path, "pcmanfm.conf", NULL);
    kf = g_key_file_new();
    if (g_key_file_load_from_file(kf, path, 0, NULL))
    {
        fm_app_config_load_from_key_file(cfg, kf);
        fm_config_load_from_key_file(FM_CONFIG(cfg), kf);
        found = TRUE;
        if (was_ini)
            *was_ini = TRUE;
    }
    g_key_file_free(kf);
    g_free(path);
    return found;
}

static void fm_app_config_load_system_profiles(FmAppConfig *cfg, const char *name)
{
    const gchar * const *dirs = g_get_system_config_dirs();
    const gchar * const *dir;

    for (dir = dirs; *dir; ++dir)
    {
        char *dir_path = g_build_filename(*dir, "pcmanfm", name, NULL);

        fm_app_config_load_profile_dir(cfg, dir_path, NULL);
        g_free(dir_path);
    }
}

char *fm_app_config_get_profile_dir(const char *name)
{
    if (!name || !*name || strcmp(name, "default") == 0)
        return g_build_filename(g_get_user_config_dir(), "pcmanfm", NULL);
    return g_build_filename(g_get_user_config_dir(), "pcmanfm", name, NULL);
}

static void fm_app_config_load_user_profile(FmAppConfig *cfg, const char *name,
                                             const char *old_name)
{
    gboolean is_flat = (!name || !*name || strcmp(name, "default") == 0);
    char *very_old_path = g_strconcat(g_get_user_config_dir(), "/pcmanfm/", old_name,
                                      ".conf", NULL);
    char *dir = fm_app_config_get_profile_dir(name);
    /* Only relevant for the "default" profile: where its own config
     * used to live, back when every profile (including "default") got
     * its own "~/.config/pcmanfm/<name>/" subdirectory. Checked as a
     * migration source below so upgrading doesn't lose existing
     * settings; never written to again once migrated. */
    char *legacy_dir = is_flat
        ? g_build_filename(g_get_user_config_dir(), "pcmanfm", "default", NULL)
        : NULL;
    gboolean needs_resave = FALSE;

    if (G_UNLIKELY(g_file_test(very_old_path, G_FILE_TEST_EXISTS)))
    {
        /* pre-multi-profile top-level "~/.config/pcmanfm/<old_name>.conf" --
         * older still than the per-profile-subdirectory scheme above. */
        GKeyFile *kf = g_key_file_new();

        if (g_key_file_load_from_file(kf, very_old_path, 0, NULL))
        {
            fm_app_config_load_from_key_file(cfg, kf);
            fm_config_load_from_key_file(FM_CONFIG(cfg), kf);
        }
        g_key_file_free(kf);
        g_unlink(very_old_path);
        needs_resave = TRUE;
    }
    else if (!fm_app_config_load_profile_dir(cfg, dir, NULL)
             && legacy_dir && fm_app_config_load_profile_dir(cfg, legacy_dir, NULL))
        needs_resave = TRUE;

    if (needs_resave)
    {
        /* One-time upgrade: whatever we just loaded, from wherever
         * above it was found, gets written straight back out to this
         * profile's current, canonical location, and the old location
         * cleaned up, so this migration only ever runs once. */
        fm_app_config_save_profile(cfg, name);
        if (legacy_dir)
        {
            char *old_kdl = g_build_filename(legacy_dir, "pcmanfm.kdl", NULL);
            char *old_conf = g_build_filename(legacy_dir, "pcmanfm.conf", NULL);

            g_unlink(old_kdl);
            g_unlink(old_conf);
            g_rmdir(legacy_dir); /* only succeeds once it's otherwise empty */
            g_free(old_kdl);
            g_free(old_conf);
        }
    }
    g_free(very_old_path);
    g_free(dir);
    g_free(legacy_dir);
}

#if !FM_CHECK_VERSION(1, 2, 0)
static void fm_app_config_load_folder_config_cache(const char *name)
{
    char *dir = fm_app_config_get_profile_dir(name);
    char *path = g_build_filename(dir, "dir-settings.conf", NULL);

    g_free(dir);
    fc_cache = g_key_file_new();
    g_key_file_load_from_file(fc_cache, path, 0, NULL);
    g_free(path);
}
#endif

void fm_app_config_load_from_profile(FmAppConfig* cfg, const char* name)
{
    const char* old_name = name;

    if(!name || !*name)
    {
        name = "default";
        old_name = "pcmanfm";
    }

    fm_app_config_load_system_profiles(cfg, name);
    fm_app_config_load_user_profile(cfg, name, old_name);

#if !FM_CHECK_VERSION(1, 2, 0)
    fm_app_config_load_folder_config_cache(name);
#endif
}

#if FM_CHECK_VERSION(1, 0, 2)
static gboolean _get_config_for_non_native_path(FmFolderConfig **fc_ptr, FmPath *path,
                                                FmSortMode *mode, FmFolderModelCol *by,
#else
static gboolean _get_config_for_non_native_path(FmFolderConfig **fc_ptr, FmPath *path,
                                                GtkSortType *mode, gint *by,
#endif
                                                FmStandardViewMode *view_mode,
                                                gboolean *show_hidden, char ***columns)
{
    FmPath *sub_path;
    FmFolderConfig *fc;

#if FM_CHECK_VERSION(1, 2, 0)
    sub_path = fm_path_get_scheme_path(path);
#else
    for (sub_path = path; fm_path_get_parent(sub_path) != NULL; )
        sub_path = fm_path_get_parent(sub_path);
#endif
    fm_folder_config_close(*fc_ptr, NULL);
    fc = fm_folder_config_open(sub_path);
    *fc_ptr = fc;

    if (!fm_folder_config_is_empty(fc))
    {
        _parse_config_for_path(fc, mode, by, view_mode, show_hidden, columns);
        return TRUE;
    }
    if (strncmp(fm_path_get_basename(sub_path), "search:", 7) == 0)
    {
        if (view_mode)
            *view_mode = FM_FV_LIST_VIEW;
        if (show_hidden)
            *show_hidden = TRUE;
#if FM_CHECK_VERSION(1, 0, 2)
        if (columns)
        {
            static char *def[] = {"name", "desc", "dirname", "size", "mtime", NULL};
            *columns = def;
        }
#endif
        return TRUE;
    }
    return FALSE;
}

#if FM_CHECK_VERSION(1, 0, 2)
gboolean fm_app_config_get_config_for_path(FmPath *path, FmSortMode *mode,
                                           FmFolderModelCol *by,
#else
gboolean fm_app_config_get_config_for_path(FmPath *path, GtkSortType *mode,
                                           gint *by,
#endif
                                           FmStandardViewMode *view_mode,
                                           gboolean *show_hidden,
                                           char ***columns)
{
    FmFolderConfig *fc;
    gboolean ret = TRUE;

    if (mode)
        *mode = app_config->sort_type;
    if (by)
        *by = app_config->sort_by;
    if (view_mode)
        *view_mode = app_config->view_mode;
    if (show_hidden)
        *show_hidden = app_config->show_hidden;
#if FM_CHECK_VERSION(1, 0, 2)
    if (columns)
        *columns = app_config->columns;
#endif
    fc = fm_folder_config_open(path);
    if (!fm_folder_config_is_empty(fc))
        _parse_config_for_path(fc, mode, by, view_mode, show_hidden, columns);
    else if (!fm_path_is_native(path))
        ret = _get_config_for_non_native_path(&fc, path, mode, by, view_mode,
                                              show_hidden, columns);
    else
        ret = FALSE;
    fm_folder_config_close(fc, NULL);
    return ret;
}

static FmFolderConfig *_open_config_for_save_path(FmPath *path, char **columns,
                                                   FmStandardViewMode *view_mode)
{
    FmPath *sub_path;
    FmFolderConfig *fc;

#if FM_CHECK_VERSION(1, 2, 0)
    sub_path = fm_path_get_scheme_path(path);
#else
    for (sub_path = path; fm_path_get_parent(sub_path) != NULL; )
        sub_path = fm_path_get_parent(sub_path);
#endif
    if (strncmp(fm_path_get_basename(sub_path), "search:", 7) == 0)
    {
        FmPath *search_path = fm_path_new_for_uri("search:///");

        fc = fm_folder_config_open(search_path);
        fm_path_unref(search_path);
        if (fm_folder_config_is_empty(fc) && (columns != NULL && columns[0] != NULL))
        {
            fm_folder_config_close(fc, NULL);
            return NULL;
        }
        *view_mode = FM_FV_LIST_VIEW;
        return fc;
    }
    return fm_folder_config_open(path);
}

#if FM_CHECK_VERSION(1, 0, 2)
void fm_app_config_save_config_for_path(FmPath *path, FmSortMode mode,
                                        FmFolderModelCol by,
#else
void fm_app_config_save_config_for_path(FmPath *path, GtkSortType mode, gint by,
#endif
                                        FmStandardViewMode view_mode,
                                        gboolean show_hidden, char **columns)
{
    FmFolderConfig *fc;
#if FM_CHECK_VERSION(1, 0, 2)
    char const *list[5];
    int n = 2;
#endif

    if (path == NULL)
        return;

    fc = _open_config_for_save_path(path, columns, &view_mode);
    if (fc == NULL)
        return;

#if FM_CHECK_VERSION(1, 0, 2)
    list[0] = fm_folder_model_col_get_name(by);
    if (list[0] == NULL)
        list[0] = fm_folder_model_col_get_name(FM_FOLDER_MODEL_COL_NAME);
    list[1] = FM_SORT_IS_ASCENDING(mode) ? "ascending" : "descending";
    if (mode & FM_SORT_CASE_SENSITIVE)
        list[n++] = "case";
#if FM_CHECK_VERSION(1, 2, 0)
    if (mode & FM_SORT_NO_FOLDER_FIRST)
        list[n++] = "mingle";
#endif
    list[n] = NULL;
    fm_folder_config_set_string_list(fc, "Sort", list, n);
    if (FM_STANDARD_VIEW_MODE_IS_VALID(view_mode))
        fm_folder_config_set_string(fc, "ViewMode",
                                    fm_standard_view_mode_to_str(view_mode));
    if (columns && columns[0])
        fm_folder_config_set_string_list(fc, "Columns",
                                         (const char *const *)columns,
                                         g_strv_length(columns));
    else if (columns)
        fm_folder_config_remove_key(fc, "Columns");
#else
    if (FM_FOLDER_VIEW_MODE_IS_VALID(view_mode))
        fm_folder_config_set_integer(fc, "ViewMode", view_mode);
    fm_folder_config_set_integer(fc, "sort_type", mode);
    fm_folder_config_set_integer(fc, "sort_by", by);
#endif
    fm_folder_config_set_boolean(fc, "ShowHidden", show_hidden);
    fm_folder_config_close(fc, NULL);
#if FM_CHECK_VERSION(1, 2, 0)
    pcmanfm_save_config(FALSE);
#endif
}

void fm_app_config_clear_config_for_path(FmPath *path)
{
    FmFolderConfig *fc = fm_folder_config_open(path);

    fm_folder_config_purge(fc);
    fm_folder_config_close(fc, NULL);
#if FM_CHECK_VERSION(1, 2, 0)
    pcmanfm_save_config(FALSE);
#endif
}

static void fm_desktop_config_save_wallpaper(GString *buf, FmDesktopConfig *cfg)
{
    g_string_append_printf(buf, "wallpaper_common=%d\n", cfg->wallpaper_common);
    if (cfg->wallpapers && cfg->wallpapers_configured > 0)
    {
        int i;

        g_string_append_printf(buf, "wallpapers_configured=%d\n", cfg->wallpapers_configured);
        for (i = 0; i < cfg->wallpapers_configured; i++)
            if (cfg->wallpapers[i])
                g_string_append_printf(buf, "wallpaper%d=%s\n", i, cfg->wallpapers[i]);
    }
    if (cfg->wallpaper_common && cfg->wallpaper)
        g_string_append_printf(buf, "wallpaper=%s\n", cfg->wallpaper);
}

static void fm_desktop_config_save_colors(GString *buf, FmDesktopConfig *cfg)
{
    g_string_append_printf(buf, "desktop_bg=#%02x%02x%02x\n",
                           cfg->desktop_bg.red/257,
                           cfg->desktop_bg.green/257,
                           cfg->desktop_bg.blue/257);
    g_string_append_printf(buf, "desktop_fg=#%02x%02x%02x\n",
                           cfg->desktop_fg.red/257,
                           cfg->desktop_fg.green/257,
                           cfg->desktop_fg.blue/257);
    g_string_append_printf(buf, "desktop_shadow=#%02x%02x%02x\n",
                           cfg->desktop_shadow.red/257,
                           cfg->desktop_shadow.green/257,
                           cfg->desktop_shadow.blue/257);
}

void fm_app_config_save_desktop_config(GString *buf, const char *group, FmDesktopConfig *cfg)
{
    g_string_append_printf(buf, "[%s]\n"
                                "wallpaper_mode=%s\n", group,
                           fm_app_wallpaper_get_mode_name(cfg->wallpaper_mode));
    fm_desktop_config_save_wallpaper(buf, cfg);
    fm_desktop_config_save_colors(buf, cfg);
    if(cfg->desktop_font && *cfg->desktop_font)
        g_string_append_printf(buf, "desktop_font=%s\n", cfg->desktop_font);
    if(cfg->folder)
        g_string_append_printf(buf, "folder=%s\n", cfg->folder);
    g_string_append_printf(buf, "show_wm_menu=%d\n", cfg->show_wm_menu);
    _save_sort(buf, cfg->desktop_sort_type, cfg->desktop_sort_by);
#if FM_CHECK_VERSION(1, 2, 0)
    g_string_append_printf(buf, "show_documents=%d\n", cfg->show_documents);
    g_string_append_printf(buf, "show_trash=%d\n", cfg->show_trash);
    g_string_append_printf(buf, "show_mounts=%d\n", cfg->show_mounts);
#endif
}

static void _save_choice(gpointer key, gpointer val, gpointer _kf)
{
    GKeyFile *kf = _kf;
    FmAutorunChoice *choice = val;
    char *value;

    if (!choice->dont_ask && !choice->last_used)
        return;
    value = g_strconcat(choice->dont_ask ? "*" : "",
                        choice->last_used ? choice->last_used : "", NULL);
    g_key_file_set_string(kf, "autorun", (char *)key, value);
    g_free(value);
}

/* Same as _save_sort() above, but for pcmanfm.conf's own "ui"/"sort"
 * key (a GKeyFile string list) rather than the desktop-items cache
 * file's hand-written text (which _save_sort() still serves). */
#if FM_CHECK_VERSION(1, 0, 2)
static void _save_sort_kf(GKeyFile *kf, const char *group, FmSortMode mode,
                          FmFolderModelCol col)
{
    const char *name = fm_folder_model_col_get_name(col);
    const char *list[4];
    int n = 0;

    if (name == NULL)
        name = fm_folder_model_col_get_name(FM_FOLDER_MODEL_COL_NAME);
    list[n++] = name;
    list[n++] = FM_SORT_IS_ASCENDING(mode) ? "ascending" : "descending";
    if (mode & FM_SORT_CASE_SENSITIVE)
        list[n++] = "case";
#if FM_CHECK_VERSION(1, 2, 0)
    if (mode & FM_SORT_NO_FOLDER_FIRST)
        list[n++] = "mingle";
#endif
    g_key_file_set_string_list(kf, group, "sort", list, n);
}
#else
static void _save_sort_kf(GKeyFile *kf, const char *group, GtkSortType type, int col)
{
    g_key_file_set_integer(kf, group, "sort_type", type);
    g_key_file_set_integer(kf, group, "sort_by", col);
}
#endif

/* The config is stored on disk as KDL (see kdl-mini.c): kdl_file_save()
 * just needs a plain GKeyFile to serialize, so every write_* function
 * below builds the same groups/keys the loader above already expects --
 * none of the load-side parsing logic had to change at all. */

static void fm_app_config_write_config_section(GKeyFile *kf, FmAppConfig *cfg)
{
    g_key_file_set_integer(kf, "config", "bm_open_method", cfg->bm_open_method);
#if FM_CHECK_VERSION(1, 2, 0)
    if (cfg->home_path && cfg->home_path[0]
        && strcmp(cfg->home_path, fm_get_home_dir()) != 0)
        g_key_file_set_string(kf, "config", "home_path", cfg->home_path);
#endif
}

static void fm_app_config_write_volume_section(GKeyFile *kf, FmAppConfig *cfg)
{
    g_key_file_set_boolean(kf, "volume", "mount_on_startup", cfg->mount_on_startup);
    g_key_file_set_boolean(kf, "volume", "mount_removable", cfg->mount_removable);
    g_key_file_set_boolean(kf, "volume", "autorun", cfg->autorun);
}

static void fm_app_config_write_autorun_section(GKeyFile *kf, FmAppConfig *cfg)
{
    if (g_hash_table_size(cfg->autorun_choices) == 0)
        return;

    g_hash_table_foreach(cfg->autorun_choices, _save_choice, kf);
}

static void fm_app_config_write_ui_window_settings(GKeyFile *kf, FmAppConfig *cfg)
{
    g_key_file_set_boolean(kf, "ui", "always_show_tabs", cfg->always_show_tabs);
    g_key_file_set_integer(kf, "ui", "max_tab_chars", cfg->max_tab_chars);
    g_key_file_set_integer(kf, "ui", "win_width", cfg->win_width);
    g_key_file_set_integer(kf, "ui", "win_height", cfg->win_height);
    if (cfg->maximized)
        g_key_file_set_boolean(kf, "ui", "maximized", TRUE);
    g_key_file_set_integer(kf, "ui", "splitter_pos", cfg->splitter_pos);
    g_key_file_set_boolean(kf, "ui", "media_in_new_tab", cfg->media_in_new_tab);
    g_key_file_set_boolean(kf, "ui", "desktop_folder_new_win", cfg->desktop_folder_new_win);
    g_key_file_set_boolean(kf, "ui", "change_tab_on_drop", cfg->change_tab_on_drop);
    g_key_file_set_boolean(kf, "ui", "close_on_unmount", cfg->close_on_unmount);
}

static void fm_app_config_write_ui_side_pane_mode(GKeyFile *kf, FmAppConfig *cfg)
{
#if FM_CHECK_VERSION(1, 2, 0)
    const char *list[2];
    int n = 0;

    g_key_file_set_boolean(kf, "ui", "focus_previous", cfg->focus_previous);
    if (cfg->side_pane_mode & FM_SP_HIDE)
        list[n++] = "hidden";
    list[n++] = fm_side_pane_get_mode_name(cfg->side_pane_mode & FM_SP_MODE_MASK);
    g_key_file_set_string_list(kf, "ui", "side_pane_mode", list, n);
#else
    g_key_file_set_integer(kf, "ui", "side_pane_mode", cfg->side_pane_mode);
#endif
}

static void fm_app_config_write_ui_view_settings(GKeyFile *kf, FmAppConfig *cfg)
{
#if FM_CHECK_VERSION(1, 0, 2)
    g_key_file_set_string(kf, "ui", "view_mode", fm_standard_view_mode_to_str(cfg->view_mode));
#else
    g_key_file_set_integer(kf, "ui", "view_mode", cfg->view_mode);
#endif
    g_key_file_set_boolean(kf, "ui", "show_hidden", cfg->show_hidden);
    _save_sort_kf(kf, "ui", cfg->sort_type, cfg->sort_by);
#if FM_CHECK_VERSION(1, 0, 2)
    if (cfg->columns && cfg->columns[0])
        g_key_file_set_string_list(kf, "ui", "columns",
                                   (const char *const *)cfg->columns,
                                   g_strv_length(cfg->columns));
#endif
}

static void fm_app_config_write_ui_toolbar_settings(GKeyFile *kf, FmAppConfig *cfg)
{
    const char *list[5];
    int n = 0;

    if (!cfg->tb.visible)
        list[n++] = "hidden";
    if (cfg->tb.new_win)
        list[n++] = "newwin";
    if (cfg->tb.new_tab)
        list[n++] = "newtab";
    if (cfg->tb.nav)
        list[n++] = "navigation";
    if (cfg->tb.home)
        list[n++] = "home";
    g_key_file_set_string_list(kf, "ui", "toolbar", list, n);
}

static void fm_app_config_write_ui_section(GKeyFile *kf, FmAppConfig *cfg)
{
    fm_app_config_write_ui_window_settings(kf, cfg);
    fm_app_config_write_ui_side_pane_mode(kf, cfg);
    fm_app_config_write_ui_view_settings(kf, cfg);
    fm_app_config_write_ui_toolbar_settings(kf, cfg);
    g_key_file_set_boolean(kf, "ui", "show_statusbar", cfg->show_statusbar);
    g_key_file_set_boolean(kf, "ui", "pathbar_mode_buttons", cfg->pathbar_mode_buttons);
}

static void fm_app_config_write_profile_file(GKeyFile *kf, const char *dir_path)
{
    char *path = g_build_filename(dir_path, "pcmanfm.kdl", NULL);

    kdl_file_save(kf, path);
    g_free(path);
}

void fm_app_config_save_profile(FmAppConfig* cfg, const char* name)
{
    char* dir_path;

    if(!name || !*name)
        name = "default";

    dir_path = fm_app_config_get_profile_dir(name);
    if(g_mkdir_with_parents(dir_path, 0700) != -1)
    {
        GKeyFile *kf = g_key_file_new();

        fm_app_config_write_config_section(kf, cfg);
        fm_app_config_write_volume_section(kf, cfg);
        fm_app_config_write_autorun_section(kf, cfg);
        fm_app_config_write_ui_section(kf, cfg);
        fm_app_config_write_appearance_section(kf, cfg);
        fm_config_write_to_key_file(kf, FM_CONFIG(cfg));

        fm_app_config_write_profile_file(kf, dir_path);
        g_key_file_free(kf);

#if FM_CHECK_VERSION(1, 2, 0)
        fm_folder_config_save_cache();
#else
        fm_folder_config_save_cache(dir_path);
#endif
    }
    g_free(dir_path);
}

void fm_app_config_set_autorun_choice(FmAppConfig *cfg,
                                      const char *content_type,
                                      const char *app, gboolean dont_ask)
{
    FmAutorunChoice *choice;

    if (content_type == NULL)
        return;
    choice = g_hash_table_lookup(cfg->autorun_choices, content_type);
    if (choice)
        g_free(choice->last_used);
    else
    {
        choice = g_slice_new(FmAutorunChoice);
        g_hash_table_insert(cfg->autorun_choices, g_strdup(content_type), choice);
    }
    choice->last_used = g_strdup(app);
    choice->dont_ask = dont_ask;
}

typedef struct
{
    const char *name;
    FmWallpaperMode mode;
} _WPModeDesc;

static const _WPModeDesc _wp_modes[] = {
    { "color", FM_WP_COLOR },
    { "stretch", FM_WP_STRETCH },
    { "fit", FM_WP_FIT },
    { "center", FM_WP_CENTER },
    { "tile", FM_WP_TILE },
    { "crop", FM_WP_CROP },
    { "screen", FM_WP_SCREEN }
};

FmWallpaperMode fm_app_wallpaper_get_mode_by_name(const char *name)
{
    guint i;
    if (name) for (i = 0; i < G_N_ELEMENTS(_wp_modes); i++)
        if (strcmp(_wp_modes[i].name, name) == 0)
            return _wp_modes[i].mode;
    return (FmWallpaperMode)-1;
}

const char *fm_app_wallpaper_get_mode_name(FmWallpaperMode mode)
{
    guint i;
    for (i = 0; i < G_N_ELEMENTS(_wp_modes); i++)
        if (_wp_modes[i].mode == mode)
            return _wp_modes[i].name;
    return NULL;
}

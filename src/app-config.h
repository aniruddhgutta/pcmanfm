#ifndef __APP_CONFIG_H__
#define __APP_CONFIG_H__

#include <libfm-archive/fm.h>
#include <libfm-archive/fm-gtk.h>
#include <gtk/gtk.h>

#include "pcmanfm.h"

G_BEGIN_DECLS

#define app_config   ((FmAppConfig*)fm_config)

#define FM_APP_CONFIG_TYPE              (fm_app_config_get_type())
#define FM_APP_CONFIG(obj)              (G_TYPE_CHECK_INSTANCE_CAST((obj),\
            FM_APP_CONFIG_TYPE, FmAppConfig))
#define FM_APP_CONFIG_CLASS(klass)      (G_TYPE_CHECK_CLASS_CAST((klass),\
            FM_APP_CONFIG_TYPE, FmAppConfigClass))
#define IS_FM_APP_CONFIG(obj)           (G_TYPE_CHECK_INSTANCE_TYPE((obj),\
            FM_APP_CONFIG_TYPE))
#define IS_FM_APP_CONFIG_CLASS(klass)   (G_TYPE_CHECK_CLASS_TYPE((klass),\
            FM_APP_CONFIG_TYPE))

typedef enum
{
    FM_WP_COLOR,
    FM_WP_STRETCH,
    FM_WP_FIT,
    FM_WP_CENTER,
    FM_WP_TILE,
    FM_WP_CROP,
    FM_WP_SCREEN
}FmWallpaperMode;

typedef enum
{
    FM_OPEN_IN_CURRENT_TAB,
    FM_OPEN_IN_NEW_TAB,
    FM_OPEN_IN_NEW_WINDOW,
    FM_OPEN_IN_LAST_ACTIVE_WINDOW,
}FmOpenMethod;

typedef struct _FmAppConfig         FmAppConfig;
typedef struct _FmAppConfigClass        FmAppConfigClass;

typedef struct
{
    FmWallpaperMode wallpaper_mode;
    char* wallpaper;
    char** wallpapers;
    int wallpapers_configured;
    gboolean wallpaper_common;
    gint configured : 1;
    gint changed : 1;
    GdkColor desktop_bg;
    GdkColor desktop_fg;
    GdkColor desktop_shadow;
    char* desktop_font;
    char *folder;
    gboolean show_wm_menu;
#if FM_CHECK_VERSION(1, 0, 2)
    FmSortMode desktop_sort_type;
    FmFolderModelCol desktop_sort_by;
#else
    GtkSortType desktop_sort_type;
    int desktop_sort_by;
#endif
#if FM_CHECK_VERSION(1, 2, 0)
    gboolean show_documents;
    gboolean show_trash;
    gboolean show_mounts;
#endif
} FmDesktopConfig;

typedef struct
{
    char *last_used;
    gboolean dont_ask;
} FmAutorunChoice;

struct _FmAppConfig
{
    FmConfig parent;
    int bm_open_method;

    gboolean mount_on_startup;
    gboolean mount_removable;
    gboolean autorun;
    GHashTable *autorun_choices;

    gboolean always_show_tabs;
    gboolean hide_close_btn;
    int max_tab_chars;
    int win_width;
    int win_height;
    int splitter_pos;
    gboolean media_in_new_tab;
    gboolean desktop_folder_new_win;
    gboolean change_tab_on_drop;
    gboolean close_on_unmount;
#if FM_CHECK_VERSION(1, 2, 0)
    gboolean focus_previous;
#endif
    gboolean maximized;
    gboolean pathbar_mode_buttons;

    FmSidePaneMode side_pane_mode;

    guint view_mode;
    gboolean show_hidden;
#if FM_CHECK_VERSION(1, 0, 2)
    FmSortMode sort_type;
    FmFolderModelCol sort_by;
    char **columns;
#else
    GtkSortType sort_type;
    int sort_by;
#endif
    gboolean show_statusbar;
#if FM_CHECK_VERSION(1, 2, 0)
    char *home_path;
#endif

    FmDesktopConfig desktop_section;

    /* "gtk" (default: use the system GTK theme untouched) or "custom"
     * (apply custom_font + every *_color field below as an application-
     * wide CSS override, highest priority -- see
     * pcmanfm_apply_appearance()). Each *_color field is a CSS color
     * string (e.g. "#1e1e1e") or NULL to leave that part of the theme
     * alone even while "custom" is otherwise active. fg_color/bg_color
     * are the fallback/default pair (the file view, mainly); every
     * other area falls back to them too when its own color isn't set,
     * so setting just those two still re-colors the whole window. */
    char *theme;
    char *custom_font;    /* Pango font description string, e.g. "Sans 10" */
    char *fg_color;
    char *bg_color;
    char *sidebar_fg_color;
    char *sidebar_bg_color;
    char *toolbar_fg_color;
    char *toolbar_bg_color;
    char *menubar_fg_color;
    char *menubar_bg_color;
    char *menu_fg_color;      /* dropdown/popup menus (incl. combo boxes) */
    char *menu_bg_color;
    char *selection_fg_color; /* selected file/row text */
    char *selection_bg_color; /* selected file/row highlight */

    struct {
        gboolean visible : 1;
        gboolean new_win : 1;
        gboolean new_tab : 1;
        gboolean nav : 1;
        gboolean home : 1;
    } tb;
};

struct _FmAppConfigClass
{
    FmConfigClass parent_class;
};

GType       fm_app_config_get_type      (void);
FmConfig*   fm_app_config_new           ();

void fm_app_config_load_from_profile(FmAppConfig* cfg, const char* name);

/* Returns a newly-allocated path to the given profile's own config
 * directory under the user's config dir: for "default" (or NULL/empty,
 * meaning the same thing), that's the flat "~/.config/pcmanfm" itself;
 * for any other, explicitly-chosen profile name, it's still its own
 * "~/.config/pcmanfm/<name>/" subdirectory, exactly as before. */
char* fm_app_config_get_profile_dir(const char* name);

void fm_app_config_load_from_key_file(FmAppConfig* cfg, GKeyFile* kf);

/* Builds and (re)applies pcmanfm's application-wide GtkCssProvider from
 * cfg->theme/custom_font/fg_color/bg_color: a no-op CSS (clearing any
 * previous override) when theme is "gtk", or a font/color override at
 * GTK_STYLE_PROVIDER_PRIORITY_APPLICATION when theme is "custom". Safe
 * to call repeatedly -- each call replaces the same provider's CSS, it
 * never stacks providers. */
void pcmanfm_apply_appearance(FmAppConfig* cfg);

void fm_app_config_save_profile(FmAppConfig* cfg, const char* name);

void fm_app_config_load_desktop_config(GKeyFile *kf, const char *group, FmDesktopConfig *cfg);
void fm_app_config_save_desktop_config(GString *buf, const char *group, FmDesktopConfig *cfg);

#if FM_CHECK_VERSION(1, 0, 2)
gboolean fm_app_config_get_config_for_path(FmPath *path, FmSortMode *mode,
                                           FmFolderModelCol *by,
                                           FmStandardViewMode *view_mode,
                                           gboolean *show_hidden,
                                           char ***columns);
void fm_app_config_save_config_for_path(FmPath *path, FmSortMode mode,
                                        FmFolderModelCol by,
                                        FmStandardViewMode view_mode,
                                        gboolean show_hidden,
                                        char **columns);
#else
gboolean fm_app_config_get_config_for_path(FmPath *path, GtkSortType *mode,
                                           gint *by, FmStandardViewMode *view_mode,
                                           gboolean *show_hidden, char ***columns);
void fm_app_config_save_config_for_path(FmPath *path, GtkSortType mode, gint by,
                                        FmStandardViewMode view_mode,
                                        gboolean show_hidden, char **columns);
#endif
void fm_app_config_clear_config_for_path(FmPath *path);

void fm_app_config_set_autorun_choice(FmAppConfig *cfg,
                                      const char *content_type,
                                      const char *app, gboolean dont_ask);

FmWallpaperMode fm_app_wallpaper_get_mode_by_name(const char *name);
const char *fm_app_wallpaper_get_mode_name(FmWallpaperMode mode);

G_END_DECLS

#endif

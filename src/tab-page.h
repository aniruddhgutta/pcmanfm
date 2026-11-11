#ifndef __FM_TAB_PAGE_H__
#define __FM_TAB_PAGE_H__

#include <gtk/gtk.h>
#include <libfm-archive/fm.h>

#include "pcmanfm.h"

G_BEGIN_DECLS


#define FM_TYPE_TAB_PAGE                (fm_tab_page_get_type())
#define FM_TAB_PAGE(obj)                (G_TYPE_CHECK_INSTANCE_CAST((obj),\
            FM_TYPE_TAB_PAGE, FmTabPage))
#define FM_TAB_PAGE_CLASS(klass)        (G_TYPE_CHECK_CLASS_CAST((klass),\
            FM_TYPE_TAB_PAGE, FmTabPageClass))
#define FM_IS_TAB_PAGE(obj)            (G_TYPE_CHECK_INSTANCE_TYPE((obj),\
            FM_TYPE_TAB_PAGE))
#define FM_IS_TAB_PAGE_CLASS(klass)    (G_TYPE_CHECK_CLASS_TYPE((klass),\
            FM_TYPE_TAB_PAGE))
#define FM_TAB_PAGE_GET_CLASS(obj)    (G_TYPE_INSTANCE_GET_CLASS((obj),\
            FM_TYPE_TAB_PAGE, FmTabPageClass))

typedef enum {
    FM_STATUS_TEXT_NORMAL,
    FM_STATUS_TEXT_SELECTED_FILES,
    FM_STATUS_TEXT_FS_INFO,
    FM_STATUS_TEXT_NUM
}FmStatusTextType;

typedef struct _FmTabPage            FmTabPage;
typedef struct _FmTabPageClass        FmTabPageClass;

struct _FmTabPage
{
    GtkHPaned parent;
    FmSidePane* side_pane;
    FmFolderView* folder_view;
    GtkBox *views;
    FmTabLabel* tab_label;
    FmNavHistory* nav_history;
    char* status_text[FM_STATUS_TEXT_NUM];
    FmFolder* folder;
    FmDndDest *dd;
#if FM_CHECK_VERSION(1, 2, 0)
    FmPath *want_focus;
#endif
#if FM_CHECK_VERSION(1, 0, 2)
    FmSortMode sort_type;
    FmFolderModelCol sort_by;
    char **columns;
    char *filter_pattern;
#else
    GtkSortType sort_type;
    int sort_by;
#endif
    guint view_mode;
    gboolean show_hidden : 1;
    gboolean own_config : 1;
    gboolean busy : 1;
    guint update_scroll_id;
};

struct _FmTabPageClass
{
    GtkHPanedClass parent_class;
    void (*chdir)(FmTabPage* page, FmPath* path);
    void (*status)(FmTabPage* page, guint type, const char* status_text);
    void (*got_focus)(FmTabPage* page);
    void (*loaded)(FmTabPage* page);
};

#define FM_SP_MODE_MASK 0x1f
#define FM_SP_HIDE      0x20

GType fm_tab_page_get_type(void);

FmTabPage* fm_tab_page_new(FmPath* path);

void fm_tab_page_chdir(FmTabPage* page, FmPath* path);

void fm_tab_page_set_show_hidden(FmTabPage* page, gboolean show_hidden);

FmPath* fm_tab_page_get_cwd(FmTabPage* page);

FmSidePane* fm_tab_page_get_side_pane(FmTabPage* page);

FmFolderView* fm_tab_page_get_folder_view(FmTabPage* page);

FmFolder* fm_tab_page_get_folder(FmTabPage* page);

FmNavHistory* fm_tab_page_get_history(FmTabPage* page);

void fm_tab_page_reload(FmTabPage* page);

void fm_tab_page_forward(FmTabPage* page);

void fm_tab_page_back(FmTabPage* page);

#if FM_CHECK_VERSION(1, 0, 2)
void fm_tab_page_history(FmTabPage* page, guint history_item);
#else
void fm_tab_page_history(FmTabPage* page, GList* history_item_link);
#endif

const char* fm_tab_page_get_title(FmTabPage* page);

const char* fm_tab_page_get_status_text(FmTabPage* page, FmStatusTextType type);

gboolean fm_tab_page_take_view_back(FmTabPage *page);
gboolean fm_tab_page_set_passive_view(FmTabPage *page, FmFolderView *view, gboolean on_right);
FmFolderView *fm_tab_page_get_passive_view(FmTabPage *page);

#if FM_CHECK_VERSION(1, 0, 2)
void fm_tab_page_set_filter_pattern(FmTabPage *page, const char *pattern);
#endif

#if FM_CHECK_VERSION(1, 2, 0)
#include "pcmanfm-modules.h"

extern GList *_tab_page_modules;
#endif

G_END_DECLS

#endif

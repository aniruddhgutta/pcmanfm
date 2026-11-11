#ifndef __PCMANFM_H__
#define __PCMANFM_H__

#include <gtk/gtk.h>
#include <libfm-archive/fm.h>

G_BEGIN_DECLS

#ifndef FM_CHECK_VERSION
#  define FM_CHECK_VERSION(...) 0
#endif

void pcmanfm_ref();

void pcmanfm_unref();

gboolean pcmanfm_open_folder(GAppLaunchContext* ctx, GList* folder_infos, gpointer user_data, GError** err);

char* pcmanfm_get_profile_dir(gboolean create);
void pcmanfm_save_config(gboolean immediate);

gboolean pcmanfm_can_open_path_in_terminal(FmPath* dir);
void pcmanfm_open_folder_in_terminal(GtkWindow* parent, FmPath* dir);

G_END_DECLS

#endif

#ifndef __PCMANFM_MODULES_H__
#define __PCMANFM_MODULES_H__

#include <libfm-archive/fm.h>

G_BEGIN_DECLS

#define FM_MODULE_tab_page_status_VERSION 1

typedef struct {
    gboolean (*init)(void);
    void (*finalize)(void);
    char * (*sel_message)(FmFileInfoList *files, gint n_files);
} FmTabPageStatusInit;

extern FmTabPageStatusInit fm_module_init_tab_page_status;

G_END_DECLS

#endif

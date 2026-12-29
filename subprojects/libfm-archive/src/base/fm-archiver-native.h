#ifndef __FM_ARCHIVER_NATIVE_H__
#define __FM_ARCHIVER_NATIVE_H__

#include <glib.h>
#include <gio/gio.h>
#include "fm-path.h"

G_BEGIN_DECLS

extern const char* const fm_archiver_native_mime_types[];

gboolean fm_archiver_native_create_archive(GAppLaunchContext* ctx, FmPathList* files);

gboolean fm_archiver_native_extract_archives(GAppLaunchContext* ctx, FmPathList* files, FmPath* dest_dir);

G_END_DECLS

#endif

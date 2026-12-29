#ifndef __FM_VFS_ARCHIVE_H__
#define __FM_VFS_ARCHIVE_H__

#include <glib.h>
#include <gio/gio.h>

G_BEGIN_DECLS

#define FM_VFS_ARCHIVE_SCHEME "archive"

GFile* fm_vfs_archive_new_root(const char* archive_local_path);

gboolean fm_vfs_archive_mime_type_is_supported(const char* content_type);

void _fm_vfs_archive_init(void);

G_END_DECLS

#endif

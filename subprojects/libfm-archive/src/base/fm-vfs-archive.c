#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "fm-vfs-archive.h"
#include "fm-file.h"

#include <archive.h>
#include <archive_entry.h>

#include <string.h>
#include <glib/gi18n-lib.h>

#define ERROR_UNSUPPORTED(err) g_set_error_literal(err, G_IO_ERROR, \
                        G_IO_ERROR_NOT_SUPPORTED, _("Operation not supported"))

typedef struct
{
    char* path;
    gboolean is_dir;
    goffset size;
    gint64 mtime;
} FmArchiveEntryInfo;

static void fm_archive_entry_info_free(FmArchiveEntryInfo* e)
{
    g_free(e->path);
    g_slice_free(FmArchiveEntryInfo, e);
}

static GList* archive_list_all_entries(const char* archive_path)
{
    struct archive* a;
    struct archive_entry* entry;
    GList* list = NULL;
    GHashTable* seen = g_hash_table_new_full(g_str_hash, g_str_equal, g_free, NULL);

    a = archive_read_new();
    archive_read_support_format_all(a);
    archive_read_support_filter_all(a);
    if(archive_read_open_filename(a, archive_path, 65536) != ARCHIVE_OK)
    {
        archive_read_free(a);
        g_hash_table_destroy(seen);
        return NULL;
    }

    while(archive_read_next_header(a, &entry) == ARCHIVE_OK)
    {
        const char* p = archive_entry_pathname(entry);
        char* norm;
        gboolean is_dir;
        size_t len;

        if(!p || !*p)
        {
            archive_read_data_skip(a);
            continue;
        }
        norm = g_strdup(p);
        len = strlen(norm);
        while(len > 0 && norm[len - 1] == '/')
            norm[--len] = '\0';
        if(len == 0)
        {
            g_free(norm);
            archive_read_data_skip(a);
            continue;
        }
        is_dir = (archive_entry_filetype(entry) == AE_IFDIR);

        {
            char* dup = g_strdup(norm);
            char* s = dup;
            while((s = strchr(s, '/')) != NULL)
            {
                *s = '\0';
                if(!g_hash_table_contains(seen, dup))
                {
                    FmArchiveEntryInfo* d = g_slice_new0(FmArchiveEntryInfo);
                    d->path = g_strdup(dup);
                    d->is_dir = TRUE;
                    list = g_list_prepend(list, d);
                    g_hash_table_add(seen, g_strdup(dup));
                }
                *s = '/';
                ++s;
            }
            g_free(dup);
        }

        if(!g_hash_table_contains(seen, norm))
        {
            FmArchiveEntryInfo* e = g_slice_new0(FmArchiveEntryInfo);
            e->path = g_strdup(norm);
            e->is_dir = is_dir;
            e->size = is_dir ? 0 : archive_entry_size(entry);
            e->mtime = archive_entry_mtime(entry);
            list = g_list_prepend(list, e);
            g_hash_table_add(seen, g_strdup(norm));
        }
        g_free(norm);

        archive_read_data_skip(a);
    }

    archive_read_close(a);
    archive_read_free(a);
    g_hash_table_destroy(seen);
    return list;
}

static void free_entry_list(GList* list)
{
    g_list_free_full(list, (GDestroyNotify)fm_archive_entry_info_free);
}

/* ---- FmVfsArchiveFile ---- */

#define FM_TYPE_VFS_ARCHIVE_FILE        (fm_vfs_archive_file_get_type())
#define FM_VFS_ARCHIVE_FILE(o)          (G_TYPE_CHECK_INSTANCE_CAST((o), \
                                            FM_TYPE_VFS_ARCHIVE_FILE, FmVfsArchiveFile))
#define FM_IS_VFS_ARCHIVE_FILE(o)       (G_TYPE_CHECK_INSTANCE_TYPE((o), \
                                            FM_TYPE_VFS_ARCHIVE_FILE))

typedef struct _FmVfsArchiveFile        FmVfsArchiveFile;
typedef struct _FmVfsArchiveFileClass   FmVfsArchiveFileClass;

struct _FmVfsArchiveFile
{
    GObject parent;
    char* archive_path; /* absolute local fs path to the real archive file */
    char* inner_path;   /* path inside the archive, no leading slash, "" for root */
};

struct _FmVfsArchiveFileClass
{
    GObjectClass parent_class;
};

static void fm_vfs_archive_g_file_init(GFileIface* iface);
static void fm_vfs_archive_fm_file_init(FmFileInterface* iface);

GType fm_vfs_archive_file_get_type(void);

G_DEFINE_TYPE_WITH_CODE(FmVfsArchiveFile, fm_vfs_archive_file, G_TYPE_OBJECT,
                        G_IMPLEMENT_INTERFACE(G_TYPE_FILE, fm_vfs_archive_g_file_init)
                        G_IMPLEMENT_INTERFACE(FM_TYPE_FILE, fm_vfs_archive_fm_file_init))

static void fm_vfs_archive_file_finalize(GObject* object)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(object);

    g_free(item->archive_path);
    g_free(item->inner_path);

    G_OBJECT_CLASS(fm_vfs_archive_file_parent_class)->finalize(object);
}

static void fm_vfs_archive_file_class_init(FmVfsArchiveFileClass* klass)
{
    GObjectClass* gobject_class = G_OBJECT_CLASS(klass);
    gobject_class->finalize = fm_vfs_archive_file_finalize;
}

static void fm_vfs_archive_file_init(FmVfsArchiveFile* item)
{
}

static GFile* fm_vfs_archive_file_new(const char* archive_path, const char* inner_path)
{
    FmVfsArchiveFile* item = (FmVfsArchiveFile*)g_object_new(FM_TYPE_VFS_ARCHIVE_FILE, NULL);
    item->archive_path = g_strdup(archive_path);
    item->inner_path = g_strdup(inner_path ? inner_path : "");
    return (GFile*)item;
}

GFile* fm_vfs_archive_new_root(const char* archive_local_path)
{
    return fm_vfs_archive_file_new(archive_local_path, "");
}

static char* vfs_archive_build_uri(FmVfsArchiveFile* item)
{
    char* esc_archive = g_uri_escape_string(item->archive_path, "/", FALSE);
    char* uri;
    /* NOTE: FmPath silently strips trailing slashes from any path
     * component while parsing a generic URI (see fm_path_new_relative()/
     * _fm_path_new_child_len() in fm-path.c), so a URI ending in just a
     * slash with nothing after it ("...!/ ") would come back out of a
     * fm_path_new_for_uri()/fm_path_to_uri() round-trip as "...!" with
     * the slash silently gone. To stay round-trip-safe through FmPath,
     * never emit a bare trailing slash: the archive root is serialized
     * as "...!" (no slash at all), and a non-empty inner path is
     * serialized as "...!/<inner>" (which never ends in a bare slash
     * either, since inner_path itself never has a trailing slash). */
    if(item->inner_path[0] == '\0')
        uri = g_strdup_printf("%s://%s!", FM_VFS_ARCHIVE_SCHEME, esc_archive);
    else
    {
        char* esc_inner = g_uri_escape_string(item->inner_path, "/", FALSE);
        uri = g_strdup_printf("%s://%s!/%s", FM_VFS_ARCHIVE_SCHEME, esc_archive, esc_inner);
        g_free(esc_inner);
    }
    g_free(esc_archive);
    return uri;
}

static GFile* _fm_vfs_archive_dup(GFile* file)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    return fm_vfs_archive_file_new(item->archive_path, item->inner_path);
}

static guint _fm_vfs_archive_hash(GFile* file)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    return g_str_hash(item->archive_path) ^ g_str_hash(item->inner_path);
}

static gboolean _fm_vfs_archive_equal(GFile* file1, GFile* file2)
{
    FmVfsArchiveFile* a = FM_VFS_ARCHIVE_FILE(file1);
    FmVfsArchiveFile* b = FM_VFS_ARCHIVE_FILE(file2);
    return g_str_equal(a->archive_path, b->archive_path) &&
           g_str_equal(a->inner_path, b->inner_path);
}

static gboolean _fm_vfs_archive_is_native(GFile* file)
{
    return FALSE;
}

static gboolean _fm_vfs_archive_has_uri_scheme(GFile* file, const char* uri_scheme)
{
    return g_ascii_strcasecmp(uri_scheme, FM_VFS_ARCHIVE_SCHEME) == 0;
}

static char* _fm_vfs_archive_get_uri_scheme(GFile* file)
{
    return g_strdup(FM_VFS_ARCHIVE_SCHEME);
}

static char* _fm_vfs_archive_get_basename(GFile* file)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    if(item->inner_path[0] == '\0')
        return g_path_get_basename(item->archive_path);
    return g_path_get_basename(item->inner_path);
}

static char* _fm_vfs_archive_get_path(GFile* file)
{
    return NULL;
}

static char* _fm_vfs_archive_get_uri(GFile* file)
{
    return vfs_archive_build_uri(FM_VFS_ARCHIVE_FILE(file));
}

static char* _fm_vfs_archive_get_parse_name(GFile* file)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    if(item->inner_path[0] == '\0')
        return g_strdup(item->archive_path);
    return g_strdup_printf("%s!/%s", item->archive_path, item->inner_path);
}

static GFile* _fm_vfs_archive_get_parent(GFile* file)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    if(item->inner_path[0] == '\0')
    {
        char* dir = g_path_get_dirname(item->archive_path);
        GFile* parent = g_file_new_for_path(dir);
        g_free(dir);
        return parent;
    }
    else
    {
        char* dir = g_path_get_dirname(item->inner_path);
        GFile* parent;
        if(g_strcmp0(dir, ".") == 0)
            parent = fm_vfs_archive_file_new(item->archive_path, "");
        else
            parent = fm_vfs_archive_file_new(item->archive_path, dir);
        g_free(dir);
        return parent;
    }
}

static gboolean _fm_vfs_archive_prefix_matches(GFile* prefix, GFile* file)
{
    FmVfsArchiveFile* p;
    FmVfsArchiveFile* f;
    size_t plen;

    if(!FM_IS_VFS_ARCHIVE_FILE(prefix) || !FM_IS_VFS_ARCHIVE_FILE(file))
        return FALSE;
    p = FM_VFS_ARCHIVE_FILE(prefix);
    f = FM_VFS_ARCHIVE_FILE(file);
    if(!g_str_equal(p->archive_path, f->archive_path))
        return FALSE;
    if(p->inner_path[0] == '\0')
        return f->inner_path[0] != '\0';
    plen = strlen(p->inner_path);
    return strncmp(p->inner_path, f->inner_path, plen) == 0 &&
           f->inner_path[plen] == '/';
}

static char* _fm_vfs_archive_get_relative_path(GFile* parent, GFile* descendant)
{
    FmVfsArchiveFile* p;
    FmVfsArchiveFile* d;
    size_t plen;

    if(!FM_IS_VFS_ARCHIVE_FILE(parent) || !FM_IS_VFS_ARCHIVE_FILE(descendant))
        return NULL;
    p = FM_VFS_ARCHIVE_FILE(parent);
    d = FM_VFS_ARCHIVE_FILE(descendant);
    if(!g_str_equal(p->archive_path, d->archive_path))
        return NULL;
    if(p->inner_path[0] == '\0')
        return d->inner_path[0] ? g_strdup(d->inner_path) : NULL;
    plen = strlen(p->inner_path);
    if(strncmp(p->inner_path, d->inner_path, plen) == 0 && d->inner_path[plen] == '/')
        return g_strdup(d->inner_path + plen + 1);
    return NULL;
}

static GFile* _fm_vfs_archive_resolve_relative_path(GFile* file, const char* relative_path)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    char* new_inner;

    if(!relative_path || !*relative_path)
        return g_object_ref(file);
    if(item->inner_path[0] == '\0')
        new_inner = g_strdup(relative_path);
    else
        new_inner = g_strdup_printf("%s/%s", item->inner_path, relative_path);
    {
        GFile* ret = fm_vfs_archive_file_new(item->archive_path, new_inner);
        g_free(new_inner);
        return ret;
    }
}

static GFile* _fm_vfs_archive_get_child_for_display_name(GFile* file,
                                                          const char* display_name,
                                                          GError** error)
{
    return _fm_vfs_archive_resolve_relative_path(file, display_name);
}

static GFileInfo* build_info_for_entry(const char* name, gboolean is_dir,
                                        goffset size, gint64 mtime,
                                        const char* attributes)
{
    GFileInfo* info = g_file_info_new();
    GIcon* icon;

    g_file_info_set_name(info, name);
    g_file_info_set_display_name(info, name);
    g_file_info_set_edit_name(info, name);
    g_file_info_set_is_symlink(info, FALSE);
    g_file_info_set_attribute_boolean(info, G_FILE_ATTRIBUTE_STANDARD_IS_BACKUP, FALSE);
    g_file_info_set_file_type(info, is_dir ? G_FILE_TYPE_DIRECTORY : G_FILE_TYPE_REGULAR);
    g_file_info_set_size(info, size);
    if(mtime > 0)
    {
        GDateTime* dt = g_date_time_new_from_unix_local(mtime);
        if(dt)
        {
            g_file_info_set_modification_date_time(info, dt);
            g_date_time_unref(dt);
        }
    }
    g_file_info_set_is_hidden(info, name[0] == '.');

    if(is_dir)
    {
        g_file_info_set_content_type(info, "inode/directory");
        icon = g_content_type_get_icon("inode/directory");
    }
    else
    {
        gboolean uncertain;
        char* content_type = g_content_type_guess(name, NULL, 0, &uncertain);
        g_file_info_set_content_type(info, content_type ? content_type : "application/octet-stream");
        icon = g_content_type_get_icon(content_type ? content_type : "application/octet-stream");
        g_free(content_type);
    }
    if(icon)
    {
        g_file_info_set_icon(info, icon);
        g_object_unref(icon);
    }

    g_file_info_set_attribute_boolean(info, G_FILE_ATTRIBUTE_ACCESS_CAN_READ, TRUE);
    g_file_info_set_attribute_boolean(info, G_FILE_ATTRIBUTE_ACCESS_CAN_WRITE, FALSE);
    g_file_info_set_attribute_boolean(info, G_FILE_ATTRIBUTE_ACCESS_CAN_DELETE, FALSE);
    g_file_info_set_attribute_boolean(info, G_FILE_ATTRIBUTE_ACCESS_CAN_RENAME, FALSE);

    return info;
}

static GFileInfo* _fm_vfs_archive_query_info(GFile* file, const char* attributes,
                                             GFileQueryInfoFlags flags,
                                             GCancellable* cancellable, GError** error)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    GFileInfo* info;
    GList* entries;
    GList* l;
    char* base;

    if(item->inner_path[0] == '\0')
    {
        base = g_path_get_basename(item->archive_path);
        info = build_info_for_entry(base, TRUE, 0, 0, attributes);
        g_free(base);
        return info;
    }

    entries = archive_list_all_entries(item->archive_path);
    if(!entries)
    {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                    _("Cannot read archive \xe2\x80\x9c%s\xe2\x80\x9d"), item->archive_path);
        return NULL;
    }

    base = g_path_get_basename(item->inner_path);
    for(l = entries; l; l = l->next)
    {
        FmArchiveEntryInfo* e = l->data;
        if(g_str_equal(e->path, item->inner_path))
        {
            info = build_info_for_entry(base, e->is_dir, e->size, e->mtime, attributes);
            g_free(base);
            free_entry_list(entries);
            return info;
        }
    }
    g_free(base);
    free_entry_list(entries);

    g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                _("\xe2\x80\x9c%s\xe2\x80\x9d not found in archive"), item->inner_path);
    return NULL;
}

/* ---- enumerator ---- */

#define FM_TYPE_VFS_ARCHIVE_ENUMERATOR       (fm_vfs_archive_enumerator_get_type())
#define FM_VFS_ARCHIVE_ENUMERATOR(o)         (G_TYPE_CHECK_INSTANCE_CAST((o), \
                                                FM_TYPE_VFS_ARCHIVE_ENUMERATOR, FmVfsArchiveEnumerator))

typedef struct _FmVfsArchiveEnumerator      FmVfsArchiveEnumerator;
typedef struct _FmVfsArchiveEnumeratorClass FmVfsArchiveEnumeratorClass;

struct _FmVfsArchiveEnumerator
{
    GFileEnumerator parent;
    GList* infos; /* GFileInfo*, remaining to be returned */
};

struct _FmVfsArchiveEnumeratorClass
{
    GFileEnumeratorClass parent_class;
};

GType fm_vfs_archive_enumerator_get_type(void);
G_DEFINE_TYPE(FmVfsArchiveEnumerator, fm_vfs_archive_enumerator, G_TYPE_FILE_ENUMERATOR)

static GFileInfo* _fm_vfs_archive_enumerator_next_file(GFileEnumerator* enumerator,
                                                        GCancellable* cancellable,
                                                        GError** error)
{
    FmVfsArchiveEnumerator* enu = FM_VFS_ARCHIVE_ENUMERATOR(enumerator);
    GFileInfo* info;

    if(!enu->infos)
        return NULL;
    info = G_FILE_INFO(enu->infos->data);
    enu->infos = g_list_delete_link(enu->infos, enu->infos);
    return info;
}

static gboolean _fm_vfs_archive_enumerator_close(GFileEnumerator* enumerator,
                                                  GCancellable* cancellable,
                                                  GError** error)
{
    return TRUE;
}

static void fm_vfs_archive_enumerator_dispose(GObject* object)
{
    FmVfsArchiveEnumerator* enu = FM_VFS_ARCHIVE_ENUMERATOR(object);
    if(enu->infos)
    {
        g_list_free_full(enu->infos, g_object_unref);
        enu->infos = NULL;
    }
    G_OBJECT_CLASS(fm_vfs_archive_enumerator_parent_class)->dispose(object);
}

static void fm_vfs_archive_enumerator_class_init(FmVfsArchiveEnumeratorClass* klass)
{
    GObjectClass* gobject_class = G_OBJECT_CLASS(klass);
    GFileEnumeratorClass* enumerator_class = G_FILE_ENUMERATOR_CLASS(klass);

    gobject_class->dispose = fm_vfs_archive_enumerator_dispose;
    enumerator_class->next_file = _fm_vfs_archive_enumerator_next_file;
    enumerator_class->close_fn = _fm_vfs_archive_enumerator_close;
}

static void fm_vfs_archive_enumerator_init(FmVfsArchiveEnumerator* enu)
{
}

static GFileEnumerator* _fm_vfs_archive_enumerate_children(GFile* file,
                                                            const char* attributes,
                                                            GFileQueryInfoFlags flags,
                                                            GCancellable* cancellable,
                                                            GError** error)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    FmVfsArchiveEnumerator* enu;
    GList* entries;
    GList* l;
    GHashTable* added;
    size_t prefix_len = item->inner_path[0] ? strlen(item->inner_path) : 0;

    entries = archive_list_all_entries(item->archive_path);
    if(!entries)
    {
        g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
                    _("Cannot read archive \xe2\x80\x9c%s\xe2\x80\x9d"), item->archive_path);
        return NULL;
    }

    enu = (FmVfsArchiveEnumerator*)g_object_new(FM_TYPE_VFS_ARCHIVE_ENUMERATOR,
                                                "container", file, NULL);
    added = g_hash_table_new(g_str_hash, g_str_equal);

    for(l = entries; l; l = l->next)
    {
        FmArchiveEntryInfo* e = l->data;
        const char* rel;
        char* child_name;

        if(item->inner_path[0] == '\0')
        {
            if(strchr(e->path, '/'))
                continue;
            rel = e->path;
        }
        else
        {
            if(strncmp(e->path, item->inner_path, prefix_len) != 0 ||
               e->path[prefix_len] != '/')
                continue;
            rel = e->path + prefix_len + 1;
            if(strchr(rel, '/'))
                continue;
        }

        if(g_hash_table_contains(added, rel))
            continue;
        child_name = g_strdup(rel);
        g_hash_table_add(added, child_name);

        enu->infos = g_list_prepend(enu->infos,
                        build_info_for_entry(rel, e->is_dir, e->size, e->mtime, attributes));
    }

    g_hash_table_unref(added);
    free_entry_list(entries);
    enu->infos = g_list_reverse(enu->infos);
    return (GFileEnumerator*)enu;
}

/* ---- read stream ---- */

#define FM_TYPE_VFS_ARCHIVE_INPUT_STREAM       (fm_vfs_archive_input_stream_get_type())
#define FM_VFS_ARCHIVE_INPUT_STREAM(o)         (G_TYPE_CHECK_INSTANCE_CAST((o), \
                                                FM_TYPE_VFS_ARCHIVE_INPUT_STREAM, FmVfsArchiveInputStream))

typedef struct _FmVfsArchiveInputStream      FmVfsArchiveInputStream;
typedef struct _FmVfsArchiveInputStreamClass FmVfsArchiveInputStreamClass;

struct _FmVfsArchiveInputStream
{
    GFileInputStream parent;
    struct archive* a;
};

struct _FmVfsArchiveInputStreamClass
{
    GFileInputStreamClass parent_class;
};

GType fm_vfs_archive_input_stream_get_type(void);
G_DEFINE_TYPE(FmVfsArchiveInputStream, fm_vfs_archive_input_stream, G_TYPE_FILE_INPUT_STREAM)

static gssize _fm_vfs_archive_input_stream_read(GInputStream* stream, void* buffer,
                                                 gsize count, GCancellable* cancellable,
                                                 GError** error)
{
    FmVfsArchiveInputStream* s = FM_VFS_ARCHIVE_INPUT_STREAM(stream);
    la_ssize_t n;

    if(!s->a)
        return 0;
    n = archive_read_data(s->a, buffer, count);
    if(n < 0)
    {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_FAILED,
                            archive_error_string(s->a));
        return -1;
    }
    return (gssize)n;
}

static gboolean _fm_vfs_archive_input_stream_close(GInputStream* stream,
                                                    GCancellable* cancellable,
                                                    GError** error)
{
    FmVfsArchiveInputStream* s = FM_VFS_ARCHIVE_INPUT_STREAM(stream);
    if(s->a)
    {
        archive_read_close(s->a);
        archive_read_free(s->a);
        s->a = NULL;
    }
    return TRUE;
}

static void fm_vfs_archive_input_stream_class_init(FmVfsArchiveInputStreamClass* klass)
{
    GInputStreamClass* stream_class = G_INPUT_STREAM_CLASS(klass);
    stream_class->read_fn = _fm_vfs_archive_input_stream_read;
    stream_class->close_fn = _fm_vfs_archive_input_stream_close;
}

static void fm_vfs_archive_input_stream_init(FmVfsArchiveInputStream* s)
{
}

static GFileInputStream* _fm_vfs_archive_read_fn(GFile* file, GCancellable* cancellable,
                                                  GError** error)
{
    FmVfsArchiveFile* item = FM_VFS_ARCHIVE_FILE(file);
    struct archive* a;
    struct archive_entry* entry;
    FmVfsArchiveInputStream* s;

    if(item->inner_path[0] == '\0')
    {
        ERROR_UNSUPPORTED(error);
        return NULL;
    }

    a = archive_read_new();
    archive_read_support_format_all(a);
    archive_read_support_filter_all(a);
    if(archive_read_open_filename(a, item->archive_path, 65536) != ARCHIVE_OK)
    {
        g_set_error_literal(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND, archive_error_string(a));
        archive_read_free(a);
        return NULL;
    }

    while(archive_read_next_header(a, &entry) == ARCHIVE_OK)
    {
        const char* p = archive_entry_pathname(entry);
        char* norm;
        size_t len;
        gboolean match;

        if(!p)
        {
            archive_read_data_skip(a);
            continue;
        }
        norm = g_strdup(p);
        len = strlen(norm);
        while(len > 0 && norm[len - 1] == '/')
            norm[--len] = '\0';
        match = (len > 0 && g_str_equal(norm, item->inner_path));
        g_free(norm);

        if(match)
        {
            s = (FmVfsArchiveInputStream*)g_object_new(FM_TYPE_VFS_ARCHIVE_INPUT_STREAM, NULL);
            s->a = a;
            return (GFileInputStream*)s;
        }
        archive_read_data_skip(a);
    }

    archive_read_close(a);
    archive_read_free(a);
    g_set_error(error, G_IO_ERROR, G_IO_ERROR_NOT_FOUND,
               _("\xe2\x80\x9c%s\xe2\x80\x9d not found in archive"), item->inner_path);
    return NULL;
}

static void fm_vfs_archive_g_file_init(GFileIface* iface)
{
    iface->dup = _fm_vfs_archive_dup;
    iface->hash = _fm_vfs_archive_hash;
    iface->equal = _fm_vfs_archive_equal;
    iface->is_native = _fm_vfs_archive_is_native;
    iface->has_uri_scheme = _fm_vfs_archive_has_uri_scheme;
    iface->get_uri_scheme = _fm_vfs_archive_get_uri_scheme;
    iface->get_basename = _fm_vfs_archive_get_basename;
    iface->get_path = _fm_vfs_archive_get_path;
    iface->get_uri = _fm_vfs_archive_get_uri;
    iface->get_parse_name = _fm_vfs_archive_get_parse_name;
    iface->get_parent = _fm_vfs_archive_get_parent;
    iface->prefix_matches = _fm_vfs_archive_prefix_matches;
    iface->get_relative_path = _fm_vfs_archive_get_relative_path;
    iface->resolve_relative_path = _fm_vfs_archive_resolve_relative_path;
    iface->get_child_for_display_name = _fm_vfs_archive_get_child_for_display_name;
    iface->enumerate_children = _fm_vfs_archive_enumerate_children;
    iface->query_info = _fm_vfs_archive_query_info;
    iface->read_fn = _fm_vfs_archive_read_fn;
}

static void fm_vfs_archive_fm_file_init(FmFileInterface* iface)
{
}

/* ---- registration ---- */

static GFile* _fm_vfs_archive_new_for_uri(const char* uri)
{
    const char* rest;
    const char* bang;
    char* archive_part;
    char* inner_part;
    char* archive_path;
    char* inner_path;
    GFile* file;

    g_return_val_if_fail(uri != NULL, NULL);

    rest = strstr(uri, "://");
    if(!rest)
        return fm_vfs_archive_file_new(uri, "");
    rest += 3;

    bang = strstr(rest, "!/");
    if(bang)
    {
        archive_part = g_strndup(rest, bang - rest);
        inner_part = g_strdup(bang + 2);
    }
    else
    {
        /* no "!/" found: either a bare trailing "!" (archive root,
         * our own canonical form emitted by vfs_archive_build_uri()),
         * or no "!" at all. Either way the inner path is empty; strip
         * a trailing "!" if present so it doesn't get baked into the
         * archive path used for actual filesystem access. */
        size_t rest_len = strlen(rest);
        if(rest_len > 0 && rest[rest_len - 1] == '!')
            archive_part = g_strndup(rest, rest_len - 1);
        else
            archive_part = g_strdup(rest);
        inner_part = g_strdup("");
    }

    archive_path = g_uri_unescape_string(archive_part, "/");
    inner_path = g_uri_unescape_string(inner_part, "/");
    g_free(archive_part);
    g_free(inner_part);

    file = fm_vfs_archive_file_new(archive_path ? archive_path : rest,
                                   inner_path ? inner_path : "");
    g_free(archive_path);
    g_free(inner_path);
    return file;
}

static const char* const supported_mime_types[] =
{
    "application/zip",
    "application/x-tar",
    "application/x-compressed-tar",
    "application/x-bzip-compressed-tar",
    "application/x-xz-compressed-tar",
    "application/x-7z-compressed",
    "application/x-rar",
    "application/vnd.rar",
    NULL
};

gboolean fm_vfs_archive_mime_type_is_supported(const char* content_type)
{
    const char* const* p;
    if(!content_type)
        return FALSE;
    for(p = supported_mime_types; *p; ++p)
    {
        if(g_content_type_equals(content_type, *p))
            return TRUE;
    }
    return FALSE;
}

static FmFileInitTable vfs_archive_init_table =
{
    .new_for_uri = &_fm_vfs_archive_new_for_uri
};

void _fm_vfs_archive_init(void)
{
    fm_file_add_vfs(FM_VFS_ARCHIVE_SCHEME, &vfs_archive_init_table);
}

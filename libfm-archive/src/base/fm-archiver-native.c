#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "fm-archiver-native.h"

#include <archive.h>
#include <archive_entry.h>
#include <glib/gstdio.h>
#include <string.h>
#include <stdio.h>
#include <limits.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>

const char* const fm_archiver_native_mime_types[] =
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

static char* native_path_to_local(FmPath* path)
{
    GFile* gf;
    char* local;

    if(!path)
        return NULL;
    gf = fm_path_to_gfile(path);
    local = g_file_get_path(gf);
    g_object_unref(gf);
    return local;
}

static gboolean add_entry_to_archive(struct archive* a, const char* full_path, const char* base_dir)
{
    struct stat st;
    struct archive_entry* entry;
    const char* rel;
    gboolean ok = TRUE;

    if(lstat(full_path, &st) != 0)
        return FALSE;

    rel = full_path + strlen(base_dir);
    while(*rel == '/')
        ++rel;
    if(*rel == '\0')
        rel = full_path;

    entry = archive_entry_new();
    archive_entry_set_pathname(entry, rel);
    archive_entry_copy_stat(entry, &st);

    if(S_ISLNK(st.st_mode))
    {
        char buf[PATH_MAX];
        ssize_t len = readlink(full_path, buf, sizeof(buf) - 1);
        if(len >= 0)
        {
            buf[len] = '\0';
            archive_entry_set_symlink(entry, buf);
        }
        if(archive_write_header(a, entry) != ARCHIVE_OK)
            ok = FALSE;
    }
    else if(S_ISDIR(st.st_mode))
    {
        GDir* dir;
        const char* name;

        if(archive_write_header(a, entry) != ARCHIVE_OK)
            ok = FALSE;

        dir = g_dir_open(full_path, 0, NULL);
        if(dir)
        {
            while((name = g_dir_read_name(dir)))
            {
                char* child = g_build_filename(full_path, name, NULL);
                if(!add_entry_to_archive(a, child, base_dir))
                    ok = FALSE;
                g_free(child);
            }
            g_dir_close(dir);
        }
    }
    else if(S_ISREG(st.st_mode))
    {
        FILE* fp = fopen(full_path, "rb");

        if(archive_write_header(a, entry) != ARCHIVE_OK)
            ok = FALSE;
        else if(fp)
        {
            char buf[65536];
            size_t n;
            while((n = fread(buf, 1, sizeof(buf), fp)) > 0)
            {
                if(archive_write_data(a, buf, n) < 0)
                {
                    ok = FALSE;
                    break;
                }
            }
        }
        else
            ok = FALSE;

        if(fp)
            fclose(fp);
    }
    else if(archive_write_header(a, entry) != ARCHIVE_OK)
        ok = FALSE;

    archive_entry_free(entry);
    return ok;
}

static char* make_unique_archive_path(const char* dir, const char* base)
{
    char* path = g_strdup_printf("%s/%s.zip", dir, base);
    int n = 1;

    while(g_file_test(path, G_FILE_TEST_EXISTS))
    {
        g_free(path);
        path = g_strdup_printf("%s/%s (%d).zip", dir, base, n++);
    }
    return path;
}

gboolean fm_archiver_native_create_archive(GAppLaunchContext* ctx, FmPathList* files)
{
    GList* l;
    char* first_local;
    char* dir;
    char* base;
    char* archive_path;
    struct archive* a;
    gboolean ok = TRUE;

    (void)ctx;

    if(!files)
        return FALSE;
    l = fm_path_list_peek_head_link(files);
    if(!l)
        return FALSE;

    first_local = native_path_to_local(FM_PATH(l->data));
    if(!first_local)
        return FALSE;

    dir = g_path_get_dirname(first_local);
    base = g_path_get_basename(first_local);
    archive_path = make_unique_archive_path(dir, base);
    g_free(dir);
    g_free(base);
    g_free(first_local);

    a = archive_write_new();
    archive_write_set_format_zip(a);
    if(archive_write_open_filename(a, archive_path) != ARCHIVE_OK)
    {
        archive_write_free(a);
        g_free(archive_path);
        return FALSE;
    }

    for(l = fm_path_list_peek_head_link(files); l; l = l->next)
    {
        char* local = native_path_to_local(FM_PATH(l->data));
        char* parent_dir;

        if(!local)
            continue;
        parent_dir = g_path_get_dirname(local);
        if(!add_entry_to_archive(a, local, parent_dir))
            ok = FALSE;
        g_free(parent_dir);
        g_free(local);
    }

    archive_write_close(a);
    archive_write_free(a);
    g_free(archive_path);
    return ok;
}

static char* strip_archive_extension(const char* base)
{
    static const char* double_exts[] = { ".tar.gz", ".tar.bz2", ".tar.xz", NULL };
    const char** p;
    char* stem = g_strdup(base);
    char* dot;

    for(p = double_exts; *p; ++p)
    {
        if(g_str_has_suffix(stem, *p))
        {
            stem[strlen(stem) - strlen(*p)] = '\0';
            return stem;
        }
    }
    dot = strrchr(stem, '.');
    if(dot && dot != stem)
        *dot = '\0';
    return stem;
}

static gboolean extract_one_archive(const char* archive_path, const char* dest_dir)
{
    struct archive* a;
    struct archive* ext;
    struct archive_entry* entry;
    int flags;
    int r;
    gboolean ok = TRUE;

    if(g_mkdir_with_parents(dest_dir, 0755) != 0 && errno != EEXIST)
        return FALSE;

    a = archive_read_new();
    archive_read_support_format_all(a);
    archive_read_support_filter_all(a);

    ext = archive_write_disk_new();
    flags = ARCHIVE_EXTRACT_TIME | ARCHIVE_EXTRACT_PERM |
            ARCHIVE_EXTRACT_ACL | ARCHIVE_EXTRACT_FFLAGS |
            ARCHIVE_EXTRACT_SECURE_NODOTDOT | ARCHIVE_EXTRACT_SECURE_SYMLINKS;
    archive_write_disk_set_options(ext, flags);
    archive_write_disk_set_standard_lookup(ext);

    if(archive_read_open_filename(a, archive_path, 65536) != ARCHIVE_OK)
    {
        archive_read_free(a);
        archive_write_free(ext);
        return FALSE;
    }

    for(;;)
    {
        const char* entry_path;
        char* full_path;

        r = archive_read_next_header(a, &entry);
        if(r == ARCHIVE_EOF)
            break;
        if(r < ARCHIVE_WARN)
        {
            ok = FALSE;
            break;
        }
        if(r < ARCHIVE_OK)
            ok = FALSE;

        entry_path = archive_entry_pathname(entry);
        if(!entry_path)
            continue;
        full_path = g_build_filename(dest_dir, entry_path, NULL);
        archive_entry_set_pathname(entry, full_path);

        r = archive_write_header(ext, entry);
        if(r < ARCHIVE_OK)
            ok = FALSE;
        else if(r != ARCHIVE_EOF && archive_entry_size(entry) > 0)
        {
            const void* buf;
            size_t size;
            la_int64_t offset;

            for(;;)
            {
                r = archive_read_data_block(a, &buf, &size, &offset);
                if(r == ARCHIVE_EOF)
                    break;
                if(r < ARCHIVE_OK)
                {
                    ok = FALSE;
                    break;
                }
                if(archive_write_data_block(ext, buf, size, offset) < ARCHIVE_OK)
                {
                    ok = FALSE;
                    break;
                }
            }
        }
        if(archive_write_finish_entry(ext) < ARCHIVE_OK)
            ok = FALSE;

        g_free(full_path);
    }

    archive_read_close(a);
    archive_read_free(a);
    archive_write_close(ext);
    archive_write_free(ext);
    return ok;
}

static gboolean archive_has_single_root(const char* archive_path)
{
    struct archive* a;
    struct archive_entry* entry;
    char* root = NULL;
    gboolean single = TRUE;
    gboolean any = FALSE;

    a = archive_read_new();
    archive_read_support_format_all(a);
    archive_read_support_filter_all(a);
    if(archive_read_open_filename(a, archive_path, 65536) != ARCHIVE_OK)
    {
        archive_read_free(a);
        return FALSE;
    }

    while(archive_read_next_header(a, &entry) == ARCHIVE_OK)
    {
        const char* path = archive_entry_pathname(entry);
        const char* slash;
        char* first;

        if(!path || !*path)
        {
            archive_read_data_skip(a);
            continue;
        }
        any = TRUE;
        slash = strchr(path, '/');
        first = slash ? g_strndup(path, slash - path) : g_strdup(path);

        if(!root)
            root = first;
        else
        {
            if(strcmp(root, first) != 0)
                single = FALSE;
            g_free(first);
        }
        archive_read_data_skip(a);
        if(!single)
            break;
    }

    archive_read_close(a);
    archive_read_free(a);

    g_free(root);
    return single && any;
}

gboolean fm_archiver_native_extract_archives(GAppLaunchContext* ctx, FmPathList* files, FmPath* dest_dir)
{
    GList* l;
    gboolean ok = TRUE;
    char* dest_local = NULL;

    (void)ctx;

    if(!files)
        return FALSE;

    if(dest_dir)
        dest_local = native_path_to_local(dest_dir);

    for(l = fm_path_list_peek_head_link(files); l; l = l->next)
    {
        char* archive_local = native_path_to_local(FM_PATH(l->data));
        char* archive_dir;
        char* dest_base;
        char* base;
        char* stem;
        char* target;

        if(!archive_local)
            continue;

        archive_dir = g_path_get_dirname(archive_local);
        dest_base = dest_local ? dest_local : archive_dir;

        if(archive_has_single_root(archive_local))
            target = g_strdup(dest_base);
        else
        {
            base = g_path_get_basename(archive_local);
            stem = strip_archive_extension(base);
            target = g_build_filename(dest_base, stem, NULL);
            g_free(stem);
            g_free(base);
        }

        if(!extract_one_archive(archive_local, target))
            ok = FALSE;

        g_free(target);
        g_free(archive_dir);
        g_free(archive_local);
    }

    g_free(dest_local);
    return ok;
}

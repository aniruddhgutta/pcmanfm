#ifdef HAVE_CONFIG_H
#include <config.h>
#endif

#include "kdl-mini.h"
#include <glib/gstdio.h>
#include <string.h>
#include <stdio.h>

/* ---------------------------------------------------------------------
 * tiny scanner
 * ------------------------------------------------------------------ */

typedef struct
{
    const char *p;   /* current position */
    const char *end;
} Scanner;

/* Skips whitespace and "// ..." line comments. Returns TRUE if a newline
 * was crossed while skipping (used to decide where a node's argument
 * list ends -- KDL nodes are one per line in everything we write and in
 * any sane hand edit). */
static gboolean skip_ws(Scanner *s)
{
    gboolean saw_nl = FALSE;

    for (;;)
    {
        if (s->p >= s->end)
            return saw_nl;
        if (*s->p == '\n')
        {
            saw_nl = TRUE;
            s->p++;
        }
        else if (g_ascii_isspace(*s->p))
            s->p++;
        else if (s->p + 1 < s->end && s->p[0] == '/' && s->p[1] == '/')
        {
            s->p += 2;
            while (s->p < s->end && *s->p != '\n')
                s->p++;
        }
        else
            return saw_nl;
    }
}

static gboolean is_bare_char(char c)
{
    return g_ascii_isalnum(c) || c == '_' || c == '-' || c == '.' || c == '+';
}

/* Reads one quoted string (the opening quote must already be consumed),
 * unescaping \" \\ \n \t, and appends it to @out. Leaves s->p just past
 * the closing quote. */
static void read_quoted(Scanner *s, GString *out)
{
    while (s->p < s->end && *s->p != '"')
    {
        if (*s->p == '\\' && s->p + 1 < s->end)
        {
            char c = s->p[1];
            switch (c)
            {
            case 'n': g_string_append_c(out, '\n'); break;
            case 't': g_string_append_c(out, '\t'); break;
            case '"': g_string_append_c(out, '"'); break;
            case '\\': g_string_append_c(out, '\\'); break;
            default: g_string_append_c(out, c); break;
            }
            s->p += 2;
        }
        else
            g_string_append_c(out, *s->p++);
    }
    if (s->p < s->end)
        s->p++; /* closing quote */
}

/* Reads one token (quoted string or bare word) starting at s->p (which
 * must not be whitespace). Returns a newly-allocated string, or NULL if
 * nothing token-shaped is there (e.g. we're sitting on '{'/'}'). */
static char *read_token(Scanner *s)
{
    GString *out;

    if (s->p >= s->end)
        return NULL;
    if (*s->p == '"')
    {
        s->p++;
        out = g_string_new(NULL);
        read_quoted(s, out);
        return g_string_free(out, FALSE);
    }
    if (!is_bare_char(*s->p))
        return NULL;
    out = g_string_new(NULL);
    while (s->p < s->end && is_bare_char(*s->p))
        g_string_append_c(out, *s->p++);
    return g_string_free(out, FALSE);
}

/* ---------------------------------------------------------------------
 * reader: KDL -> GKeyFile
 * ------------------------------------------------------------------ */

/* Reads one child node ("key value..." on its own line) inside a
 * section's { }, and sets it as @group/key=value in @kf. */
static void read_child_node(Scanner *s, GKeyFile *kf, const char *group)
{
    char *key = read_token(s);
    GPtrArray *args;
    char *val;

    if (!key)
        return;

    args = g_ptr_array_new_with_free_func(g_free);
    for (;;)
    {
        gboolean nl = skip_ws(s);
        char *tok;

        if (nl || s->p >= s->end || *s->p == '}' || *s->p == '{')
            break;
        tok = read_token(s);
        if (!tok)
            break;
        g_ptr_array_add(args, tok);
    }

    if (args->len == 0)
        val = g_strdup("");
    else
    {
        GString *joined = g_string_new(NULL);
        guint i;

        for (i = 0; i < args->len; i++)
        {
            if (i > 0)
                g_string_append_c(joined, ';');
            g_string_append(joined, (char *)g_ptr_array_index(args, i));
        }
        val = g_string_free(joined, FALSE);
    }
    g_key_file_set_string(kf, group, key, val);
    g_free(val);
    g_ptr_array_free(args, TRUE);
    g_free(key);
}

/* Reads one top-level "section { ... }" node. Nodes without a { } block
 * at the top level are skipped (not part of this file's shape). */
static void read_top_node(Scanner *s, GKeyFile *kf)
{
    char *name = read_token(s);

    if (!name)
        return;
    skip_ws(s);
    if (s->p < s->end && *s->p == '{')
    {
        s->p++;
        for (;;)
        {
            skip_ws(s);
            if (s->p >= s->end || *s->p == '}')
                break;
            read_child_node(s, kf, name);
        }
        if (s->p < s->end && *s->p == '}')
            s->p++;
    }
    g_free(name);
}

GKeyFile *kdl_file_load(const char *path)
{
    char *text;
    gsize len;
    GKeyFile *kf;
    Scanner s;

    if (!g_file_get_contents(path, &text, &len, NULL))
        return NULL;

    kf = g_key_file_new();
    s.p = text;
    s.end = text + len;
    for (;;)
    {
        skip_ws(&s);
        if (s.p >= s.end)
            break;
        read_top_node(&s, kf);
    }
    g_free(text);
    return kf;
}

/* ---------------------------------------------------------------------
 * writer: GKeyFile -> KDL
 * ------------------------------------------------------------------ */

static gboolean is_bare_safe(const char *str)
{
    const char *p;

    if (!str || !*str)
        return FALSE;
    if (g_ascii_isdigit(*str))
        return FALSE; /* avoid ever looking like a bare number */
    for (p = str; *p; p++)
        if (!is_bare_char(*p) || *p == '+')
            return FALSE;
    return TRUE;
}

static gboolean looks_like_number_or_bool(const char *str)
{
    const char *p = str;

    if (strcmp(str, "true") == 0 || strcmp(str, "false") == 0)
        return TRUE;
    if (*p == '-' || *p == '+')
        p++;
    if (!*p)
        return FALSE;
    for (; *p; p++)
        if (!g_ascii_isdigit(*p))
            return FALSE;
    return TRUE;
}

static void write_quoted(GString *buf, const char *str)
{
    const char *p;

    g_string_append_c(buf, '"');
    for (p = str; *p; p++)
    {
        switch (*p)
        {
        case '"': g_string_append(buf, "\\\""); break;
        case '\\': g_string_append(buf, "\\\\"); break;
        case '\n': g_string_append(buf, "\\n"); break;
        case '\t': g_string_append(buf, "\\t"); break;
        default: g_string_append_c(buf, *p); break;
        }
    }
    g_string_append_c(buf, '"');
}

/* Writes one node name or argument token, quoting it only if it isn't
 * already a safe bare word/number/bool. */
static void write_token(GString *buf, const char *str)
{
    if (looks_like_number_or_bool(str) || is_bare_safe(str))
        g_string_append(buf, str);
    else
        write_quoted(buf, str);
}

gboolean kdl_file_save(GKeyFile *kf, const char *path)
{
    GString *buf = g_string_sized_new(1024);
    char **groups;
    gsize n_groups, gi;
    char *tmp_path, *dir;
    gboolean ok;

    groups = g_key_file_get_groups(kf, &n_groups);
    for (gi = 0; gi < n_groups; gi++)
    {
        char **keys;
        gsize n_keys, ki;

        if (gi > 0)
            g_string_append_c(buf, '\n');
        write_token(buf, groups[gi]);
        g_string_append(buf, " {\n");

        keys = g_key_file_get_keys(kf, groups[gi], &n_keys, NULL);
        for (ki = 0; keys && ki < n_keys; ki++)
        {
            char *val = g_key_file_get_string(kf, groups[gi], keys[ki], NULL);
            char **parts;
            int pi;

            g_string_append(buf, "    ");
            write_token(buf, keys[ki]);
            if (val && *val)
            {
                parts = g_strsplit(val, ";", -1);
                for (pi = 0; parts[pi]; pi++)
                {
                    if (!*parts[pi] && !parts[pi + 1])
                        break; /* trailing empty piece from a trailing ';' */
                    g_string_append_c(buf, ' ');
                    write_token(buf, parts[pi]);
                }
                g_strfreev(parts);
            }
            else
                g_string_append(buf, " \"\"");
            g_string_append_c(buf, '\n');
            g_free(val);
        }
        g_strfreev(keys);
        g_string_append(buf, "}\n");
    }
    g_strfreev(groups);

    dir = g_path_get_dirname(path);
    g_mkdir_with_parents(dir, 0700);
    g_free(dir);

    tmp_path = g_strconcat(path, ".tmp", NULL);
    ok = g_file_set_contents(tmp_path, buf->str, buf->len, NULL);
    if (ok)
        ok = (g_rename(tmp_path, path) == 0);
    g_free(tmp_path);
    g_string_free(buf, TRUE);
    return ok;
}

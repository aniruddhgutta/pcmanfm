/*
 *      kdl-mini.h
 *
 *      A tiny, dependency-free KDL (https://kdl.dev) reader/writer, scoped
 *      to exactly what pcmanfm's own config file needs: a flat two-level
 *      document (top-level "section" nodes, each holding simple "key value"
 *      or "key value1 value2 ..." child nodes). It is not a general-purpose
 *      KDL library -- it doesn't support KDL's full type-annotation,
 *      multiline-string or slashdash syntax -- but every file it writes is
 *      valid KDL any real KDL tool can read, and it happily re-reads
 *      anything a human writes in that same plain shape.
 *
 *      To keep the actual config semantics (types, defaults, migration,
 *      the 1000+ lines of logic in app-config.c) completely untouched and
 *      therefore zero-risk, this works as a format adapter in front of the
 *      existing GKeyFile-based code: kdl_file_load() parses a .kdl file
 *      into a plain GKeyFile (one top-level KDL node == one GKeyFile
 *      group, one child node == one key), and kdl_file_save() serializes a
 *      GKeyFile back out as KDL text. Every value round-trips as the exact
 *      text GKeyFile already stores internally (GKeyFile itself has no
 *      notion of int/bool/string -- g_key_file_get_integer() etc. just
 *      parse the same stored string), so this adapter needs no per-key
 *      type knowledge at all.
 */
#ifndef KDL_MINI_H
#define KDL_MINI_H

#include <glib.h>

G_BEGIN_DECLS

/* Parse a .kdl file at @path into a freshly created GKeyFile. Returns NULL
 * (not a newly-allocated empty GKeyFile) if the file doesn't exist or
 * can't be read, matching g_key_file_load_from_file()'s FALSE-returning
 * callers' expectations when wrapped by kdl_file_try_load(). */
GKeyFile *kdl_file_load(const char *path);

/* Serialize @kf as KDL text and write it to @path (atomically, via a
 * temp-file-then-rename, like the rest of pcmanfm's config saving code).
 * Returns FALSE on any I/O error. */
gboolean kdl_file_save(GKeyFile *kf, const char *path);

G_END_DECLS

#endif /* KDL_MINI_H */

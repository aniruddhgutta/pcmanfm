# pcmanfm (+ libfm-archive)

A trimmed, GTK3-only fork of PCManFM, bundled with `libfm-archive` — a
renamed, vendored fork of libfm with native libarchive-based compress/
extract support, plus in-place archive browsing (see below).

`libfm-archive` installs under names distinct from any distro-packaged
`libfm` (`libfm-archive.so`, `$(datadir)/libfm-archive`,
`/etc/xdg/libfm-archive`, etc.), so it's safe to install to `/usr`
alongside a system `libfm` package — it will not touch or overwrite any
file that package owns.

## Build

Meson + Ninja:

```sh
./build.sh                 # setup, build, and install both
./build.sh --no-install    # setup and build only
PREFIX=/usr/local ./build.sh
```

Builds and installs `libfm-archive` first, then `pcmanfm`, in the
correct order. Each project's `build/` directory is only configured
(`meson setup`) once; re-running `build.sh` goes straight to `meson
compile` (== `ninja`), and Meson picks up `ccache` on its own if it's
installed, so repeat builds are fast. Delete a project's `build/`
directory to force a clean reconfigure.

## Archive browsing

Double-clicking a `.zip`/`.tar.gz`/`.tar.bz2`/`.tar.xz`/`.7z`/`.rar`
opens it in place as a folder inside pcmanfm's own window — browse into
subfolders, read files, navigate back out — instead of launching an
external archive tool. Read-only; implemented as a custom GIO backend
(`archive://` scheme) in `libfm-archive`.

Known limitation: going "Up" from deep inside nested archive folders
works normally; going "Up" from an archive's *own* top level correctly
exits back to the real containing directory.

## Layout

- `src/` — pcmanfm itself
- `libfm-archive/` — the vendored libfm-archive fork (build it first)
- `data/`, `po/` — pcmanfm's data files and translations

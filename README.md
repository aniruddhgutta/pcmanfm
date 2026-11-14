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

Meson + Ninja, via `build.sh`:

```sh
./build.sh              # build + install both (default)
./build.sh build        # build only, don't install
./build.sh clean        # remove compiled objects/binaries
./build.sh distclean    # wipe both build/ dirs entirely
./build.sh uninstall
PREFIX=/usr/local ./build.sh   # install elsewhere (default is /usr)
```

Both projects build as `release` with symbols stripped by default (set
in each `meson.build`'s `default_options`) — this is a personal fork
under full control, so there's no reason to ship debug symbols. This
cut the installed `.so`/binary footprint by roughly 60% with zero
behavior change (optimization + stripping only, nothing removed).

`libfm-archive` is also trimmed down to just what pcmanfm actually
uses: the never-built `demo`/`udisks` code paths, the unused
`libfm-pref-apps`/`lxshortcut` standalone tools and their man pages/
desktop files, and the dev-only `tests/` directory are gone, and all
translations (`po/`) were dropped — this fork is English-only now.
Source tree went from 47M to 22M.

Builds `libfm-archive` first, then `pcmanfm`, in the correct order.
Each project's `build/` directory is only configured (`meson setup`)
once; a plain build afterwards goes straight to `meson compile` (==
`ninja`), and Meson picks up `ccache` on its own if it's installed, so
repeat builds are fast.

## Archive browsing

Double-clicking a `.zip`/`.tar.gz`/`.tar.bz2`/`.tar.xz`/`.7z`/`.rar`
opens it in place as a folder inside pcmanfm's own window — browse into
subfolders, read files, navigate back out — instead of launching an
external archive tool. Read-only; implemented as a custom GIO backend
(`archive://` scheme) in `libfm-archive`.

Known limitation: going "Up" from deep inside nested archive folders
works normally; going "Up" from an archive's *own* top level correctly
exits back to the real containing directory.

## Config

pcmanfm's own config (`~/.config/pcmanfm/pcmanfm.kdl` for the default
profile — a custom `--profile name` still gets its own
`~/.config/pcmanfm/<name>/pcmanfm.kdl`) is plain
[KDL](https://kdl.dev) instead of the old ini-style format:

```kdl
ui {
    always_show_tabs false
    side_pane_mode places
    sort name ascending
    toolbar newtab navigation home
    show_statusbar true
}
```

It's genuinely two-way live: editing the file by hand while pcmanfm is
running applies the change immediately (it's file-watched, no restart
needed), and any setting changed from the UI is written back out
immediately too. An old `pcmanfm.conf` from before this — including one
still sitting in the old `~/.config/pcmanfm/default/` subdirectory, from
before the default profile's config flattened to the top level — is
detected once, loaded, and transparently upgraded in place.

`pcmanfm.kdl` is the *only* config file now: it also absorbs everything
that used to live in a separate `~/.config/libfm/libfm.conf` (icon
sizes, the terminal/archiver commands, single-click, trash/delete
confirmation, drop behavior, which Places entries show, and the rest of
the Preferences dialog) — so the one file really does cover the whole
Preferences dialog, not just the `ui`/`volume`/`autorun` tabs that were
pcmanfm's own. `libfm.conf` itself is never read again after the
one-time migration and never written to; it's just left alone, unused.

## Layout

- `src/` — pcmanfm itself
- `src/kdl-mini.{c,h}` — the small vendored KDL reader/writer backing the config above
- `libfm-archive/` — the vendored libfm-archive fork (build it first)
- `data/`, `po/` — pcmanfm's data files and translations

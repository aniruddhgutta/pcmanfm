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

## Location popup (Ctrl+L)

Ctrl+L no longer just focuses the inline toolbar path entry -- it opens
a small floating window, centered over the main window, with a
zoxide-style frecency-ranked jump list:

- Type a few letters of any directory you've actually visited before;
  matches live-filter as you type, ranked by how often and how
  recently you've been there (not just substring position).
- Up/Down moves the selection, Enter jumps to the selected (or top)
  match, or to the typed text itself if it's a real directory with no
  match selected.
- Escape closes it with no navigation.

The ranked list lives in its own small file,
`~/.config/pcmanfm/frecency.kdl` (also KDL, but separate from
`pcmanfm.kdl` -- it's data the app maintains on its own as you
navigate, not a setting you'd hand-edit, so it's kept out of the file
you do hand-edit). The popup's own floating/rounded look is
independent of the `appearance` theme below -- it always looks like a
floating overlay, whichever theme you're using for the main window.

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

Sync between the UI and the file is one-way: any setting changed from
the UI writes back out to `pcmanfm.kdl` immediately. A hand edit of the
file itself takes effect on the next launch rather than live (an
earlier version watched the file for live reload too, but that meant
telling an external edit apart from the tail end of pcmanfm's own save
reliably, which GIO's file-change notifications aren't well suited to
-- it ended up re-triggering on every save the app made for any
reason, not just appearance, causing a visible refresh loop. Simple
and correct beat clever and racy here). An old `pcmanfm.conf` from
before this — including one
still sitting in the old `~/.config/pcmanfm/default/` subdirectory, from
before the default profile's config flattened to the top level — is
detected once, loaded, and transparently upgraded in place.

A new `appearance` section controls the UI's font and colors, down to
individual areas -- sidebar, toolbar, menubar, dropdown/popup menus,
and the selected-file highlight -- for a flatter, more Nautilus-like
look:

```kdl
appearance {
    theme custom
    font "Sans 13"
    fg_color "#dcdccc"
    bg_color "#2b2b2b"
    sidebar_fg_color "#a0a0a0"
    sidebar_bg_color "#1e1e1e"
    toolbar_fg_color "#dcdccc"
    toolbar_bg_color "#333333"
    menubar_fg_color "#dcdccc"
    menubar_bg_color "#333333"
    menu_fg_color "#ffffff"
    menu_bg_color "#3a3a3a"
    selection_fg_color "#ffffff"
    selection_bg_color "#4c7899"
}
```

`theme` is the priority switch: `"gtk"` (the default) leaves the
system GTK theme completely untouched; `"custom"` applies `font` and
every `*_color` field as an application-wide override, above the
theme but below anything in your own `~/.config/gtk-3.0/gtk.css`. Any
area's color pair you leave out falls back to the plain `fg_color`/
`bg_color` pair, so setting just those two still re-colors the whole
window -- except `selection_fg_color`/`selection_bg_color`, which keep
the theme's own selection color when left unset rather than forcing
one. `"custom"` also strips the borders/shadows a theme normally draws
around the toolbar, sidebar, file-view frame, statusbar, path bar
entry, pane dividers, tab headers and popup menus -- regardless of
which colors are set, since that flat look (no leftover chrome
anywhere) is what actually reads as Nautilus-like, not just the
palette.
Like the rest of `pcmanfm.kdl`, a hand edit here takes effect on the
next launch.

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
- `src/location-popup.{c,h}` — the Ctrl+L floating zoxide-style jump popup
- `libfm-archive/` — the vendored libfm-archive fork (build it first)
- `data/`, `po/` — pcmanfm's data files and translations

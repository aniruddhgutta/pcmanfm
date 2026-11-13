#!/bin/sh
set -e

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
LIBFM_DIR="$SCRIPT_DIR/libfm-archive"
PREFIX="${PREFIX:-/usr}"
# Used for the one place this script re-invokes itself (install calls
# build). Plain "$0" breaks that when the script is run as `bash do ...`
# or `sh do ...` -- $0 is then just "do" with no directory, so the
# re-invocation becomes a bare PATH lookup and fails with "command not
# found" even though the script runs fine standalone. Rebuilding the
# path from $SCRIPT_DIR + the script's own filename works however it
# was invoked (./build.sh, bash do, a symlink, renamed, etc).
SELF="$SCRIPT_DIR/$(basename "$0")"

usage()
{
    cat <<EOF
Usage: $0 [command]

  (no command)   build + install both projects (default)
  build          build both, don't install
  install        build + install both
  clean          remove compiled objects/binaries, keep configured build/
  distclean      remove both build/ dirs entirely (next build reconfigures)
  uninstall      uninstall both via ninja

PREFIX=/usr/local $0   # install elsewhere (default is /usr)
EOF
}

# meson setup only needs to run once per build/ dir: it notices on its
# own when meson.build changes and reconfigures itself, so a plain
# `meson compile` (== ninja) is all a repeat build needs. Meson also
# picks up ccache on its own when it's installed.
configure_one()
{
    dir="$1"; shift
    [ -d "$dir/build" ] || (cd "$dir" && meson setup build --prefix="$PREFIX" "$@")
}

for_both()
{
    # run "$@ -C <build-dir>" for each project's build/ dir, if it exists
    for dir in "$LIBFM_DIR" "$SCRIPT_DIR"; do
        [ -d "$dir/build" ] && "$@" -C "$dir/build"
    done
}

cmd="${1:-install}"
case "$cmd" in
    build)
        configure_one "$LIBFM_DIR" -Dgtk=3
        echo "==> Building libfm-archive"
        meson compile -C "$LIBFM_DIR/build"
        # pcmanfm's meson.build finds libfm-archive via pkg-config, which
        # means libfm-archive has to actually be installed under $PREFIX
        # first -- an uninstalled build/ tree has no .pc file for it to
        # find. So "build" has to install libfm-archive (only) before it
        # can even configure pcmanfm; pcmanfm itself is still left
        # uninstalled, same as always.
        echo "==> Installing libfm-archive (needed to build pcmanfm against it)"
        sudo env "PATH=$PATH" meson install -C "$LIBFM_DIR/build"
        sudo ldconfig
        multiarch_pc=$(echo "$PREFIX"/lib/*-linux-gnu/pkgconfig)
        export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$multiarch_pc:$PKG_CONFIG_PATH"
        configure_one "$SCRIPT_DIR"
        echo "==> Building pcmanfm"
        meson compile -C "$SCRIPT_DIR/build"
        ;;
    install)
        "$SELF" build
        echo "==> Installing libfm-archive"
        sudo env "PATH=$PATH" meson install -C "$LIBFM_DIR/build"
        sudo ldconfig
        echo "==> Installing pcmanfm"
        sudo env "PATH=$PATH" meson install -C "$SCRIPT_DIR/build"
        ;;
    clean)
        for_both ninja clean
        ;;
    distclean)
        rm -rf "$LIBFM_DIR/build" "$SCRIPT_DIR/build"
        ;;
    uninstall)
        for_both sudo env "PATH=$PATH" ninja uninstall
        # `ninja uninstall` only reverses what's in the current install
        # manifest -- it can't know about files from an install.add_install_script()
        # call (libfm-archive's "$includedir/libfm-archive" compat symlink)
        # or about directories left empty once their contents are gone.
        # Clean those up explicitly so nothing lingers behind.
        sudo rm -f "$PREFIX/include/libfm-archive"
        # Meson (like autoconf) special-cases sysconfdir to the plain,
        # absolute /etc -- not "$PREFIX/etc" -- specifically when prefix
        # is /usr; for any other prefix (e.g. /usr/local) it stays
        # "$PREFIX/etc" as you'd expect.
        if [ "$PREFIX" = "/usr" ]; then etcdir="/etc"; else etcdir="$PREFIX/etc"; fi
        # Sweep every directory tree that only ever holds pcmanfm's or
        # libfm-archive's own files (module dirs, their pkgincludedir,
        # their datadir) and remove it if ninja's own file-by-file
        # uninstall has left it empty. find -depth processes the deepest
        # entries (e.g. share/libfm-archive/ui) before their parents, so
        # a whole now-hollow tree collapses bottom-up in one pass.
        for d in \
            "$PREFIX/lib/pcmanfm" \
            "$PREFIX/lib/"*"-linux-gnu/pcmanfm" \
            "$PREFIX/lib/libfm-archive" \
            "$PREFIX/lib/"*"-linux-gnu/libfm-archive" \
            "$PREFIX/include/libfm-archive-1.0" \
            "$PREFIX/share/pcmanfm" \
            "$PREFIX/share/libfm-archive" \
            "$etcdir/xdg/libfm-archive" \
            "$etcdir/xdg/pcmanfm"
        do
            [ -d "$d" ] && sudo find "$d" -depth -type d -empty -delete 2>/dev/null
        done
        true
        ;;
    -h|--help|help)
        usage
        ;;
    --no-install)  # kept for backwards compatibility
        "$SELF" build
        ;;
    *)
        echo "unknown command: $cmd" >&2
        usage >&2
        exit 1
        ;;
esac

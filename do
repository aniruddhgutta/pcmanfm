#!/bin/sh
set -e

PREFIX="${PREFIX:-/usr}"
DO_INSTALL=1
if [ "$1" = "--no-install" ]; then
    DO_INSTALL=0
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"

# Meson detects and uses ccache on its own when it's installed -- nothing
# to wire up manually here.

# meson setup only needs to run once per build/ dir: it's smart enough to
# notice when meson.build changes and reconfigure itself, so a plain
# `meson compile` (== ninja) is all a repeat build needs.
build_one()
{
    dir="$1"; shift
    label="$1"; shift
    echo "==> Building $label (prefix=$PREFIX)"
    cd "$dir"
    if [ ! -d build ]; then
        meson setup build --prefix="$PREFIX" "$@"
    fi
    meson compile -C build
}

build_one "$SCRIPT_DIR/libfm-archive" "libfm-archive" -Dgtk=3
if [ "$DO_INSTALL" = "1" ]; then
    sudo meson install -C "$SCRIPT_DIR/libfm-archive/build"
    sudo ldconfig
fi

export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$PKG_CONFIG_PATH"
build_one "$SCRIPT_DIR" "pcmanfm"
if [ "$DO_INSTALL" = "1" ]; then
    sudo meson install -C "$SCRIPT_DIR/build"
fi

#!/bin/sh
#
# Builds and installs libfm-archive (the vendored, renamed libfm fork
# living in ./libfm-archive, with native libarchive-based compress/
# extract support) and then pcmanfm itself, in one go.
#
# Usage:
#   ./build.sh                 # configure, build, "sudo make install" both
#   ./build.sh --no-install    # configure and build only, skip install
#   PREFIX=/usr/local ./build.sh
#
# libfm-archive installs under distinct names/paths from any distro
# -packaged libfm (libfm-archive.so, libfm-archive-gtk3.so,
# $(datadir)/libfm-archive, /etc/xdg/libfm-archive, etc.), so this is
# safe to install to the system prefix (the default, /usr) even
# alongside an existing libfm package: it will not overwrite any file
# the system package owns.

set -e

PREFIX="${PREFIX:-/usr}"
DO_INSTALL=1
if [ "$1" = "--no-install" ]; then
    DO_INSTALL=0
fi

SCRIPT_DIR="$(cd "$(dirname "$0")" && pwd)"
JOBS="$(nproc 2>/dev/null || echo 4)"

# Use ccache transparently if it's installed: makes every rebuild after
# the first (including a fresh unzip of a later delivery, as long as
# ~/.ccache survives) dramatically faster, with zero source changes.
if command -v ccache >/dev/null 2>&1; then
    export CC="ccache ${CC:-gcc}"
    export CXX="ccache ${CXX:-g++}"
    echo "==> ccache detected, builds will be cached (~/.ccache)"
else
    echo "==> ccache not found -- install it (e.g. 'sudo apt install ccache')"
    echo "    to make repeat builds much faster"
fi

# configure once per checkout, not once per build: re-running ./configure
# from scratch is most of the "slow" part of a rebuild, and it's only
# ever needed once (or after configure.ac/Makefile.am actually change,
# which the generated Makefile already detects and reconfigures for on
# its own). A plain `make` after that just recompiles what changed.
build_one()
{
    dir="$1"; shift
    label="$1"; shift
    echo "==> Building $label (prefix=$PREFIX)"
    cd "$dir"
    if [ ! -x ./configure ]; then
        DOCONFIGURE=1 ./autogen.sh "$@"
    elif [ ! -f ./config.status ]; then
        ./configure "$@"
    else
        echo "    already configured, skipping ./configure"
    fi
    make -j"$JOBS"
}

build_one "$SCRIPT_DIR/libfm-archive" "libfm-archive" \
    --prefix="$PREFIX" --with-gtk=3 \
    --disable-old-actions --disable-demo --disable-gtk-doc
if [ "$DO_INSTALL" = "1" ]; then
    sudo make install
    sudo ldconfig
fi

export PKG_CONFIG_PATH="$PREFIX/lib/pkgconfig:$PKG_CONFIG_PATH"
build_one "$SCRIPT_DIR" "pcmanfm" --prefix="$PREFIX"
if [ "$DO_INSTALL" = "1" ]; then
    sudo make install
fi

echo "==> Done."
if [ "$DO_INSTALL" = "1" ]; then
    echo "    pcmanfm and libfm-archive are installed under $PREFIX."
else
    echo "    Built but not installed (--no-install). Run again without"
    echo "    that flag, or 'sudo make install' in each directory yourself."
fi

#!/bin/sh
# usage: [PREFIX=/usr/local] ./do [build|install|clean|distclean|uninstall]
set -e
cd "$(dirname "$0")"
PREFIX=${PREFIX:-/usr}

build() {
    [ -d build ] || meson setup build --prefix="$PREFIX"
    meson compile -C build
}

case ${1:-install} in
    build) build ;;
    install) build; sudo env "PATH=$PATH" meson install -C build ;;
    clean) ninja -C build clean ;;
    distclean) rm -rf build ;;
    uninstall)
        sudo env "PATH=$PATH" ninja -C build uninstall
        sudo rm -f "$PREFIX/include/libfm-archive" ;;
    *) echo "usage: $0 [build|install|clean|distclean|uninstall]" >&2; exit 1 ;;
esac

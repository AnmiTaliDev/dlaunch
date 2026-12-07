#!/bin/sh
set -eu

if [ $# -ne 2 ]; then
    echo "usage: $0 <version> <work-dir>" >&2
    exit 2
fi

version=$1
work=$(realpath -m "$2")
src=$(cd "$(dirname "$0")/.." && pwd)
linuxdeploy_url=https://github.com/linuxdeploy/linuxdeploy/releases/download/1-alpha-20251107-1/linuxdeploy-x86_64.AppImage

mkdir -p "$work"
rm -rf "$work/build" "$work/AppDir"
meson setup "$work/build" "$src" --prefix=/usr --buildtype=release
meson compile -C "$work/build"
DESTDIR="$work/AppDir" meson install -C "$work/build"

linuxdeploy=$work/linuxdeploy-x86_64.AppImage
if [ ! -x "$linuxdeploy" ]; then
    curl -fsSL -o "$linuxdeploy" "$linuxdeploy_url"
    chmod +x "$linuxdeploy"
fi

cd "$work"
APPIMAGE_EXTRACT_AND_RUN=1 LINUXDEPLOY_OUTPUT_VERSION="$version" "$linuxdeploy" \
    --appdir "$work/AppDir" \
    --desktop-file "$work/AppDir/usr/share/applications/dlaunch.desktop" \
    --icon-file "$work/AppDir/usr/share/icons/hicolor/scalable/apps/dlaunch.svg" \
    --output appimage

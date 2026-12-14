#!/usr/bin/env bash
set -euo pipefail

if [[ $# != 2 ]]; then
    echo "Usage: $0 BUILD_DIR OUTPUT.AppImage" >&2
    exit 2
fi

build_dir=$(realpath "$1")
output=$(realpath -m "$2")
linuxdeploy=${LINUXDEPLOY:-linuxdeploy-x86_64.AppImage}
staging=$(mktemp -d)
trap 'rm -rf -- "$staging"' EXIT

appdir="$staging/AppDir"
DESTDIR="$appdir" cmake --install "$build_dir" --prefix /usr

export APPIMAGE_EXTRACT_AND_RUN=1
export EXTRA_PLATFORM_PLUGINS="${EXTRA_PLATFORM_PLUGINS:-libqoffscreen.so}"
export LDAI_OUTPUT="$staging/PicoLab.AppImage"
qt_libraries=$("${QMAKE:-qmake6}" -query QT_INSTALL_LIBS)
export LD_LIBRARY_PATH="$qt_libraries${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

"$linuxdeploy" --appdir "$appdir" --plugin qt --output appimage
install -Dm755 "$LDAI_OUTPUT" "$output"

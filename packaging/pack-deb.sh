#!/usr/bin/env bash
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Build an APPLaunch-compatible .deb for the CardputerZero.
#
#   packaging/pack-deb.sh BUILD_DIR [OUTPUT_DIR]
#
# BUILD_DIR holds the compiled `cardputer-morse` binary (aarch64).
# Layout matches M5Stack's CardputerZero AppBuilder:
#   /usr/share/APPLaunch/applications/<pkg>.desktop
#   /usr/share/APPLaunch/bin/<pkg>
#   /usr/share/APPLaunch/share/images/<pkg>.png
#   /usr/share/APPLaunch/apps/<pkg>/          (data: voice clips, word lists)
set -euo pipefail

HERE="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT="$(cd "$HERE/.." && pwd)"
BUILD_DIR="${1:?usage: pack-deb.sh BUILD_DIR [OUTPUT_DIR]}"
OUT_DIR="${2:-$ROOT/dist}"

# shellcheck disable=SC1091
source "$HERE/meta.env"
ARCH="${PKG_ARCH:-arm64}"
PREFIX=/usr/share/APPLaunch
APP_DIR="$PREFIX/apps/$PKG_NAME"

STAGE="$(mktemp -d)"
chmod 0755 "$STAGE"
trap 'rm -rf "$STAGE"' EXIT
mkdir -p "$STAGE/DEBIAN" "$STAGE$PREFIX/applications" "$STAGE$PREFIX/bin" \
         "$STAGE$PREFIX/share/images" "$STAGE$APP_DIR"

install -m 0755 "$BUILD_DIR/cardputer-morse" "$STAGE$PREFIX/bin/$PKG_NAME"
install -m 0644 "$HERE/icon.png" "$STAGE$PREFIX/share/images/$PKG_NAME.png"
if [[ -d "$ROOT/data" ]]; then cp -r "$ROOT/data/." "$STAGE$APP_DIR/"; fi

cat > "$STAGE$PREFIX/applications/$PKG_NAME.desktop" <<EOF
[Desktop Entry]
Name=$APP_NAME
Exec=$APP_EXEC
Terminal=$APP_TERMINAL
Sysplause=true
Icon=$APP_ICON
Type=Application
EOF

cat > "$STAGE/DEBIAN/control" <<EOF
Package: $PKG_NAME
Version: $PKG_VERSION-$PKG_REVISION
Architecture: $ARCH
Maintainer: $PKG_MAINTAINER
Section: APPLaunch
Priority: optional
Homepage: $PKG_HOMEPAGE
Depends: $PKG_DEPENDS
Description: $PKG_DESC
EOF
# Optional packages (Bluetooth headphones).
if [ -n "${PKG_RECOMMENDS:-}" ]; then
    sed -i "/^Description:/i Recommends: $PKG_RECOMMENDS" "$STAGE/DEBIAN/control"
fi

mkdir -p "$OUT_DIR"
OUT="$OUT_DIR/${PKG_NAME}_${PKG_VERSION}-${PKG_REVISION}_${ARCH}.deb"
dpkg-deb --root-owner-group -b "$STAGE" "$OUT"
echo "built $OUT"

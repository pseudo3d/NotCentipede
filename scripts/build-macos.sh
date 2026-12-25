#!/bin/sh
# Builds the port on macOS as a universal app (Apple silicon and Intel).
#
#   scripts/build-macos.sh [Release|Debug]           build Apeiron.app
#   scripts/build-macos.sh package                   build a Release and zip
#                                                    it for players
#
# Needs the Xcode command line tools (xcode-select --install) and CMake 3.24
# or later (for example from Homebrew: brew install cmake). Ninja is used if
# installed. The package never holds Apeiron's own files: players extract
# those from their own copy (see docs/PLAYING.md).
set -eu

ROOT=$(cd "$(dirname "$0")/.." && pwd)
CONFIG=${1:-Release}
PACKAGE=0
if [ "$CONFIG" = package ]; then
  CONFIG=Release
  PACKAGE=1
fi
BUILD="$ROOT/build/macos-$CONFIG"

GENERATOR=
if command -v ninja >/dev/null 2>&1; then GENERATOR="-G Ninja"; fi

# shellcheck disable=SC2086
cmake -S "$ROOT" -B "$BUILD" $GENERATOR \
  -DCMAKE_BUILD_TYPE="$CONFIG" \
  -DCMAKE_OSX_ARCHITECTURES="arm64;x86_64" \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=11.0
cmake --build "$BUILD" --config "$CONFIG"

APP="$BUILD/Apeiron.app"
# Ad-hoc signature: required to run on Apple silicon. It isn't a Developer ID
# signature, so the first launch of a downloaded copy needs Open Anyway in
# System Settings (see docs/PLAYING.md).
codesign --force --deep --sign - "$APP"
lipo -info "$APP/Contents/MacOS/Apeiron"
echo "Built $APP"

[ "$PACKAGE" = 1 ] || exit 0

VERSION=$(sed -n 's/^project(apeiron_port VERSION \([0-9.]*\).*/\1/p' "$ROOT/CMakeLists.txt")
NAME="apeiron-port-$VERSION-macos-universal"
OUT="$ROOT/build/package"
PKG="$OUT/$NAME"
rm -rf "$PKG" "$OUT/$NAME.zip"
mkdir -p "$PKG/extract"
cp -R "$APP" "$PKG/"
for f in apeiron_extract.py hfs.py hfsplus.py rsrc.py; do
  cp "$ROOT/tools/extract/$f" "$PKG/extract/"
done
cp "$ROOT/docs/PLAYING.md" "$PKG/README.txt"
cp "$ROOT/PERMISSION.md" "$PKG/PERMISSION.txt"

# Refuse to package anything that looks like game data.
if find "$PKG" \( -name '*.rsrc' -o -name '*.dsk' -o -name '*.img' -o -name '*.hfs' \) | grep -q .; then
  echo "Game data found in the package" >&2
  exit 1
fi

# ditto keeps the app bundle's signature and permissions intact.
ditto -c -k --sequesterRsrc --keepParent "$PKG" "$OUT/$NAME.zip"
echo "Packaged $OUT/$NAME.zip"

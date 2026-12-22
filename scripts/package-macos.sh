#!/bin/bash
# Build and package Blockfall.app as a self-contained Apple Silicon zip.
#
# Ad-hoc signing (default) works with no Apple account. Developer ID signing
# and notarization need an Apple Developer account and a stored notary profile:
#   xcrun notarytool store-credentials <profile> \
#       --apple-id you@example.com --team-id TEAMID --password <app-password>
# then:
#   scripts/package-macos.sh \
#       --sign "Developer ID Application: Your Name (TEAMID)" --notarize <profile>

set -euo pipefail

usage() {
  cat <<'EOF'
Usage: scripts/package-macos.sh [options]

Builds Release Blockfall.app (arm64), signs it, and writes a zip to dist/.

Options:
  --build-dir DIR     CMake build directory (default: build-dist)
  --out-dir DIR       Output directory for the zip (default: dist)
  --sign IDENTITY     Developer ID Application identity; default is the
                      build's ad-hoc signature (env: BLOCKFALL_SIGN_IDENTITY)
  --notarize PROFILE  Submit to Apple's notary service with the given
                      notarytool keychain profile, then staple the app.
                      Requires --sign (env: BLOCKFALL_NOTARY_PROFILE)
  -h, --help          Show this help

The zip is named Blockfall-<version>-macos.zip from Info.plist.
EOF
}

BUILD_DIR="build-dist"
OUT_DIR="dist"
SIGN_IDENTITY="${BLOCKFALL_SIGN_IDENTITY:-}"
NOTARY_PROFILE="${BLOCKFALL_NOTARY_PROFILE:-}"

while [[ $# -gt 0 ]]; do
  case "$1" in
    --build-dir)
      [[ $# -ge 2 ]] || { echo "error: --build-dir needs a value" >&2; exit 2; }
      BUILD_DIR="$2"
      shift 2
      ;;
    --out-dir)
      [[ $# -ge 2 ]] || { echo "error: --out-dir needs a value" >&2; exit 2; }
      OUT_DIR="$2"
      shift 2
      ;;
    --sign)
      [[ $# -ge 2 ]] || { echo "error: --sign needs a value" >&2; exit 2; }
      SIGN_IDENTITY="$2"
      shift 2
      ;;
    --notarize)
      [[ $# -ge 2 ]] || { echo "error: --notarize needs a value" >&2; exit 2; }
      NOTARY_PROFILE="$2"
      shift 2
      ;;
    -h|--help)
      usage
      exit 0
      ;;
    *)
      echo "error: unknown option: $1" >&2
      usage >&2
      exit 2
      ;;
  esac
done

if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "error: macOS packaging requires macOS." >&2
  exit 1
fi

if [[ -n "$NOTARY_PROFILE" && -z "$SIGN_IDENTITY" ]]; then
  echo "error: --notarize requires --sign with a Developer ID Application identity." >&2
  exit 1
fi

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

absolute_path() {
  case "$1" in
    /*) printf '%s\n' "$1" ;;
    *) printf '%s/%s\n' "$ROOT" "$1" ;;
  esac
}

BUILD_PATH="$(absolute_path "$BUILD_DIR")"
OUT_PATH="$(absolute_path "$OUT_DIR")"

CMAKE_ARGS=(-S "$ROOT" -B "$BUILD_PATH" -DCMAKE_BUILD_TYPE=Release)
# Reuse an existing raylib checkout to avoid a slow FetchContent clone.
if [[ ! -f "$BUILD_PATH/CMakeCache.txt" && -d "$ROOT/build-release/_deps/raylib-src" ]]; then
  CMAKE_ARGS+=(-DFETCHCONTENT_SOURCE_DIR_RAYLIB="$ROOT/build-release/_deps/raylib-src")
fi

cmake "${CMAKE_ARGS[@]}"
cmake --build "$BUILD_PATH" --config Release -j "$(sysctl -n hw.ncpu)"

APP="$BUILD_PATH/Blockfall.app"
if [[ ! -d "$APP" ]]; then
  echo "error: build did not produce $APP" >&2
  exit 1
fi

INFO_PLIST="$APP/Contents/Info.plist"
VERSION="$(/usr/libexec/PlistBuddy -c 'Print :CFBundleShortVersionString' "$INFO_PLIST")"
mkdir -p "$OUT_PATH"
ZIP="$OUT_PATH/Blockfall-${VERSION}-macos.zip"

if [[ -n "$SIGN_IDENTITY" ]]; then
  echo "Signing with: $SIGN_IDENTITY"
  codesign --force --options runtime --timestamp --sign "$SIGN_IDENTITY" "$APP"
else
  echo "Using ad-hoc signature (pass --sign for Developer ID distribution)."
fi
codesign --verify --strict --verbose=2 "$APP"

rm -f "$ZIP"
ditto -c -k --keepParent "$APP" "$ZIP"

if [[ -n "$NOTARY_PROFILE" ]]; then
  echo "Submitting to Apple notary service (profile: $NOTARY_PROFILE)..."
  xcrun notarytool submit "$ZIP" --keychain-profile "$NOTARY_PROFILE" --wait
  xcrun stapler staple "$APP"
  xcrun stapler validate "$APP"
  # Re-zip so the distributed archive carries the stapled ticket.
  rm -f "$ZIP"
  ditto -c -k --keepParent "$APP" "$ZIP"
  spctl --assess --type execute --verbose=2 "$APP"
fi

echo "Packaged: $ZIP"
shasum -a 256 "$ZIP"

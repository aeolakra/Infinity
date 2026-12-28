#!/usr/bin/env bash
set -euo pipefail

# Build & bundle Infinity for a connected physical iOS device (arm64)
ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
SDK_DIR="$(cd "$ROOT_DIR/../.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-ios-device"
OUT_DIR="$ROOT_DIR/builds/release/ios"

cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_SYSTEM_NAME=iOS \
  -DCMAKE_OSX_SYSROOT=iphoneos \
  -DCMAKE_OSX_ARCHITECTURES=arm64 \
  -DCMAKE_OSX_DEPLOYMENT_TARGET=15.0 \
  -DCMAKE_BUILD_TYPE=Release \
  -DPIXELZERO_ENABLE_DESKTOP_GLFW=OFF

cmake --build "$BUILD_DIR" --target pixelzero_infinity -j "$(sysctl -n hw.ncpu)"

mkdir -p "$OUT_DIR"
APP_BUNDLE="$OUT_DIR/Infinity.app"
rm -rf "$APP_BUNDLE"
mkdir -p "$APP_BUNDLE"
cp "$BUILD_DIR/pixelzero_infinity" "$APP_BUNDLE/pixelzero_infinity"
cp "$ROOT_DIR/ios/Info.plist" "$APP_BUNDLE/Info.plist"
cp "$ROOT_DIR/logo.png" "$APP_BUNDLE/logo.png"

rm -rf "$BUILD_DIR"
echo "Built iOS app bundle at: $APP_BUNDLE"
echo "Sign & install via Xcode or: xcrun devicectl device install app --device <UDID> $APP_BUNDLE"

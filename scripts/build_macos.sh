#!/usr/bin/env bash
set -euo pipefail

ROOT_DIR="$(cd "$(dirname "$0")/.." && pwd)"
BUILD_DIR="$ROOT_DIR/build-macos"

cmake -S "$ROOT_DIR" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_C_COMPILER=clang \
  -DCMAKE_CXX_COMPILER=clang++ \
  -DCMAKE_BUILD_TYPE=Release

cmake --build "$BUILD_DIR" -j "$(sysctl -n hw.ncpu)"
rm -rf "$BUILD_DIR"

echo "Built macOS binary in: $ROOT_DIR/builds/release/macos/"
ls -lh "$ROOT_DIR/builds/release/macos/"

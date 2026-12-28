#!/usr/bin/env bash
set -euo pipefail

export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK_ROOT="$(cd "$ROOT/../.." && pwd)"
BUILD="$ROOT/build-macos"
OUT_DIR="$ROOT/builds/release/macos"
APP="$OUT_DIR/Infinity.app"
SDK="$(xcrun --sdk macosx --show-sdk-path)"
CLANG="$(xcrun --sdk macosx --find clang++)"

GLFW_PREFIX="${GLFW_PREFIX:-/opt/homebrew}"
if [ ! -d "$GLFW_PREFIX/include/GLFW" ]; then
  GLFW_PREFIX="/usr/local"
fi

mkdir -p "$BUILD/obj" "$APP/Contents/MacOS" "$APP/Contents/Resources"

COMMON_FLAGS=(
  -arch arm64
  -isysroot "$SDK"
  -mmacosx-version-min=13.0
  -O2 -DNDEBUG
  -DPIXELZERO_HAS_GLFW=1
  -DPIXELZERO_DESKTOP_METAL=1
  -DPIXELZERO_DEV_HOT_RELOAD=0
  -I"$GLFW_PREFIX/include"
  -I"$SDK_ROOT/packages/foundation/include"
  -I"$SDK_ROOT/packages/testing/include"
  -I"$SDK_ROOT/vendor/freetype/include"
  -I"$SDK_ROOT/vendor/fonts"
  -I"$SDK_ROOT/vendor/harfbuzz/include"
  -I"$SDK_ROOT/vendor/stb"
  -I"$SDK_ROOT/vendor/lucide"
  -I"$ROOT/src"
  -Wno-missing-field-initializers
)

CXX_SOURCES=(
  "$SDK_ROOT/vendor/fonts/google_sans_embedded.cpp"
  "$SDK_ROOT/vendor/freetype/freetype.cpp"
  "$SDK_ROOT/vendor/harfbuzz/harfbuzz.cpp"
  "$SDK_ROOT/packages/foundation/src/app.cpp"
  "$SDK_ROOT/packages/foundation/src/runtime.cpp"
  "$SDK_ROOT/packages/foundation/src/router.cpp"
  "$SDK_ROOT/packages/foundation/src/hot_reload.cpp"
  "$SDK_ROOT/packages/foundation/src/platform/desktop_platform.cpp"
  "$SDK_ROOT/packages/foundation/src/platform/native_modules.cpp"
  "$SDK_ROOT/packages/foundation/src/platform/glfw_desktop_platform.cpp"
  "$SDK_ROOT/packages/foundation/src/render/metal_backend.cpp"
  "$SDK_ROOT/packages/foundation/src/render/vulkan_backend.cpp"
  "$SDK_ROOT/packages/foundation/src/render/text_engine.cpp"
  "$SDK_ROOT/packages/foundation/src/ui/pipeline.cpp"
  "$ROOT/src/net/infinity_proto.cpp"
  "$ROOT/src/net/transfer_engine.cpp"
  "$ROOT/src/state/infinity_store.cpp"
  "$ROOT/src/screens/onboarding_screen.cpp"
  "$ROOT/src/screens/receive_screen.cpp"
  "$ROOT/src/screens/send_screen.cpp"
  "$ROOT/src/screens/transfer_screen.cpp"
  "$ROOT/src/screens/group_screen.cpp"
  "$ROOT/src/screens/devices_screen.cpp"
  "$ROOT/src/screens/history_screen.cpp"
  "$ROOT/src/screens/settings_screen.cpp"
  "$ROOT/src/main.cpp"
)

OBJCXX_SOURCES=(
  "$SDK_ROOT/packages/foundation/src/platform/desktop_macos_ext.mm"
  "$SDK_ROOT/packages/foundation/src/render/metal_desktop_gpu.mm"
)

OBJS=()
echo "=== Compiling C++23 sources for macOS (arm64 Metal) ==="
for src in "${CXX_SOURCES[@]}"; do
  base="$(basename "$src" .cpp)"
  obj="$BUILD/obj/${base}.o"
  OBJS+=("$obj")
  "$CLANG" -std=c++23 "${COMMON_FLAGS[@]}" -c "$src" -o "$obj" &
done

for src in "${OBJCXX_SOURCES[@]}"; do
  base="$(basename "$src" .mm)"
  obj="$BUILD/obj/${base}.o"
  OBJS+=("$obj")
  "$CLANG" -std=c++23 -x objective-c++ -fobjc-arc "${COMMON_FLAGS[@]}" -c "$src" -o "$obj" &
done

wait

echo "=== Linking Infinity.app (macOS arm64) ==="
# Prefer static libglfw3.a if available so the .app is self-contained, else link dynamic + rpath
GLFW_LINK="-L$GLFW_PREFIX/lib -lglfw -Wl,-rpath,$GLFW_PREFIX/lib"
if [ -f "$GLFW_PREFIX/lib/libglfw3.a" ]; then
  GLFW_LINK="$GLFW_PREFIX/lib/libglfw3.a"
fi

"$CLANG" -arch arm64 -isysroot "$SDK" -mmacosx-version-min=13.0 \
  "${OBJS[@]}" \
  $GLFW_LINK \
  -framework Cocoa -framework Metal -framework QuartzCore \
  -framework IOKit -framework CoreVideo -framework ImageIO -framework AVFoundation -framework CoreMedia \
  -o "$APP/Contents/MacOS/Infinity"

# Generate AppIcon.icns from logo.png
if [ -f "$ROOT/logo.png" ]; then
  ICONSET="$BUILD/AppIcon.iconset"
  mkdir -p "$ICONSET"
  for sz in 16 32 64 128 256 512; do
    sips -s format png -z $sz $sz "$ROOT/logo.png" --out "$ICONSET/icon_${sz}x${sz}.png" >/dev/null
    sz2=$((sz * 2))
    sips -s format png -z $sz2 $sz2 "$ROOT/logo.png" --out "$ICONSET/icon_${sz}x${sz}@2x.png" >/dev/null
  done
  iconutil -c icns "$ICONSET" -o "$APP/Contents/Resources/AppIcon.icns" || true
  cp "$ROOT/logo.png" "$APP/Contents/Resources/logo.png"
fi

cat > "$APP/Contents/Info.plist" << 'EOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleDevelopmentRegion</key><string>en</string>
  <key>CFBundleDisplayName</key><string>Infinity</string>
  <key>CFBundleExecutable</key><string>Infinity</string>
  <key>CFBundleIconFile</key><string>AppIcon</string>
  <key>CFBundleIdentifier</key><string>com.pixelzero.infinity</string>
  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
  <key>CFBundleName</key><string>Infinity</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>1.0.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>LSMinimumSystemVersion</key><string>13.0</string>
  <key>NSHighResolutionCapable</key><true/>
  <key>CFBundleDocumentTypes</key>
  <array>
    <dict>
      <key>CFBundleTypeName</key><string>All Files</string>
      <key>CFBundleTypeRole</key><string>Viewer</string>
      <key>LSHandlerRank</key><string>Alternate</string>
      <key>LSItemContentTypes</key>
      <array>
        <string>public.item</string>
        <string>public.data</string>
        <string>public.content</string>
        <string>public.image</string>
        <string>public.movie</string>
      </array>
    </dict>
  </array>
  <key>NSLocalNetworkUsageDescription</key><string>Infinity uses your local network to discover nearby devices and transfer files directly over LAN.</string>
  <key>NSBonjourServices</key>
  <array>
    <string>_infinity._tcp</string>
    <string>_infinity-grp._tcp</string>
  </array>
</dict>
</plist>
EOF

codesign --force --deep --sign - "$APP" || true

# Build & embed native macOS Share Sheet Extension (InfinityShareExtension.appex)
if [ -f "$ROOT/macos/InfinityShareExtension.mm" ]; then
  echo "=== Building macOS Share Extension (.appex) ==="
  EXT_DIR="$APP/Contents/PlugIns/InfinityShareExtension.appex"
  rm -rf "$EXT_DIR"
  mkdir -p "$EXT_DIR/Contents/MacOS"
  "$CLANG" -arch arm64 -isysroot "$SDK" -mmacosx-version-min=13.0 \
    -O2 -fobjc-arc -fapplication-extension \
    -e _NSExtensionMain \
    "$ROOT/macos/InfinityShareExtension.mm" \
    -framework Cocoa -framework UniformTypeIdentifiers -framework Foundation \
    -o "$EXT_DIR/Contents/MacOS/InfinityShareExtension"

  cat > "$EXT_DIR/Contents/Info.plist" << 'EXTEOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleDevelopmentRegion</key><string>en</string>
  <key>CFBundleDisplayName</key><string>Infinity</string>
  <key>CFBundleExecutable</key><string>InfinityShareExtension</string>
  <key>CFBundleIdentifier</key><string>com.pixelzero.infinity.share</string>
  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
  <key>CFBundleName</key><string>Infinity</string>
  <key>CFBundlePackageType</key><string>XPC!</string>
  <key>CFBundleShortVersionString</key><string>1.0.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>LSMinimumSystemVersion</key><string>13.0</string>
  <key>NSExtension</key>
  <dict>
    <key>NSExtensionAttributes</key>
    <dict>
      <key>NSExtensionActivationRule</key>
      <dict>
        <key>NSExtensionActivationSupportsFileWithMaxCount</key><integer>100</integer>
        <key>NSExtensionActivationSupportsImageWithMaxCount</key><integer>100</integer>
        <key>NSExtensionActivationSupportsMovieWithMaxCount</key><integer>100</integer>
        <key>NSExtensionActivationSupportsAttachmentsWithMaxCount</key><integer>100</integer>
      </dict>
    </dict>
    <key>NSExtensionPointIdentifier</key><string>com.apple.share-services</string>
    <key>NSExtensionPrincipalClass</key><string>InfinityShareViewController</string>
  </dict>
</dict>
</plist>
EXTEOF

  cat > "$BUILD/share_ent.plist" << 'ENTEOF'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
  <key>com.apple.security.app-sandbox</key><true/>
</dict></plist>
ENTEOF
  codesign --force --sign - --entitlements "$BUILD/share_ent.plist" "$EXT_DIR" || true
  codesign --force --sign - "$APP" || true
fi

rm -rf "$BUILD"
echo "MACOS_BUILD_OK: $APP"

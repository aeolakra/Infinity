#!/usr/bin/env bash
set -euo pipefail

export DEVELOPER_DIR=/Applications/Xcode.app/Contents/Developer
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SDK_ROOT="$(cd "$ROOT/../.." && pwd)"
BUILD="$ROOT/build-ios-device"
OUT_DIR="$ROOT/builds/release/ios"
APP="$OUT_DIR/Infinity.app"
SDK="$(xcrun --sdk iphoneos --show-sdk-path)"
CLANG="$(xcrun --sdk iphoneos --find clang++)"

mkdir -p "$BUILD/obj" "$APP"

COMMON_FLAGS=(
  -arch arm64
  -isysroot "$SDK"
  -miphoneos-version-min=16.0
  -O2 -DNDEBUG
  -DPIXELZERO_DEV_HOT_RELOAD=0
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

OBJS=()
echo "=== Compiling C++23 sources for Physical iOS Device (iphoneos arm64) ==="
for src in "${CXX_SOURCES[@]}"; do
  base="$(basename "$src" .cpp)"
  obj="$BUILD/obj/${base}.o"
  OBJS+=("$obj")
  "$CLANG" -std=c++23 "${COMMON_FLAGS[@]}" -c "$src" -o "$obj" &
done

echo "=== Compiling Objective-C++ iOS Metal/CoreText/UIKit host (iphoneos) ==="
IOS_OBJ="$BUILD/obj/ios_host.o"
OBJS+=("$IOS_OBJ")
"$CLANG" -std=c++23 -x objective-c++ -fobjc-arc "${COMMON_FLAGS[@]}" -c "$SDK_ROOT/packages/foundation/src/platform/ios_host.mm" -o "$IOS_OBJ" &

wait

echo "=== Linking Infinity.app (iphoneos arm64) ==="
"$CLANG" -arch arm64 -isysroot "$SDK" -miphoneos-version-min=16.0 \
  "${OBJS[@]}" \
  -framework UIKit -framework Foundation -framework Metal -framework MetalKit \
  -framework CoreGraphics -framework CoreText -framework QuartzCore \
  -framework AVFoundation -framework CoreMedia -framework MediaPlayer \
  -framework WebKit -framework UniformTypeIdentifiers -framework PhotosUI -lsqlite3 \
  -o "$APP/Infinity"

APPICON_DIR="$ROOT/ios/Assets.xcassets/AppIcon.appiconset"
if [ -f "$APPICON_DIR/AppIcon-1024.png" ]; then
  cp "$APPICON_DIR/AppIcon-60@3x.png" "$APP/AppIcon60x60@3x.png"
  cp "$APPICON_DIR/AppIcon-60@2x.png" "$APP/AppIcon60x60@2x.png"
  cp "$APPICON_DIR/AppIcon-76@2x.png" "$APP/AppIcon76x76@2x.png"
  cp "$APPICON_DIR/AppIcon-1024.png"  "$APP/AppIcon1024x1024.png"
fi
if [ -f "$ROOT/logo.png" ]; then
  sips -s format png -z 360 360 "$ROOT/logo.png" --out "$APP/SplashLogo@3x.png" >/dev/null
  sips -s format png -z 240 240 "$ROOT/logo.png" --out "$APP/SplashLogo@2x.png" >/dev/null
  cp "$ROOT/logo.png" "$APP/logo.png"
fi

BUNDLE_ID="${IOS_BUNDLE_ID:-com.pixelzero.infinity}"
cat > "$APP/Info.plist" << EOF
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0">
<dict>
  <key>CFBundleDevelopmentRegion</key><string>en</string>
  <key>CFBundleDisplayName</key><string>Infinity</string>
  <key>CFBundleExecutable</key><string>Infinity</string>
  <key>CFBundleIdentifier</key><string>${BUNDLE_ID}</string>
  <key>CFBundleInfoDictionaryVersion</key><string>6.0</string>
  <key>CFBundleName</key><string>Infinity</string>
  <key>CFBundlePackageType</key><string>APPL</string>
  <key>CFBundleShortVersionString</key><string>1.0.0</string>
  <key>CFBundleVersion</key><string>1</string>
  <key>CFBundleIcons</key>
  <dict>
    <key>CFBundlePrimaryIcon</key>
    <dict>
      <key>CFBundleIconFiles</key>
      <array><string>AppIcon60x60</string></array>
    </dict>
  </dict>
  <key>LSRequiresIPhoneOS</key><true/>
  <key>UIUserInterfaceStyle</key><string>Dark</string>
  <key>UIApplicationSupportsIndirectInputEvents</key><true/>
  <key>UIApplicationSceneManifest</key>
  <dict>
    <key>UIApplicationSupportsMultipleScenes</key><false/>
    <key>UISceneConfigurations</key>
    <dict>
      <key>UIWindowSceneSessionRoleApplication</key>
      <array>
        <dict>
          <key>UISceneConfigurationName</key><string>Default Configuration</string>
          <key>UISceneDelegateClassName</key><string>PixelZeroSceneDelegate</string>
        </dict>
      </array>
    </dict>
  </dict>
  <key>UILaunchScreen</key>
  <dict>
    <key>UIImageName</key><string>SplashLogo</string>
    <key>UIImageRespectsSafeAreaInsets</key><true/>
  </dict>
  <key>UIFileSharingEnabled</key><true/>
  <key>LSSupportsOpeningDocumentsInPlace</key><true/>
  <key>CFBundleDocumentTypes</key>
  <array>
    <dict>
      <key>CFBundleTypeName</key><string>All Files</string>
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
  <key>UISupportedInterfaceOrientations</key>
  <array>
    <string>UIInterfaceOrientationPortrait</string>
    <string>UIInterfaceOrientationLandscapeLeft</string>
    <string>UIInterfaceOrientationLandscapeRight</string>
  </array>
  <key>NSAppTransportSecurity</key>
  <dict><key>NSAllowsArbitraryLoads</key><true/></dict>
</dict>
</plist>
EOF

rm -rf "$BUILD"
echo "IOS_BUILD_OK: $APP"

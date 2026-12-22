#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
app="${1:-$PWD/../dist/HoldShot.app}"
if [[ -e "$app" ]]; then echo "Please choose a new output path: $app" >&2; exit 1; fi
tmp="$(mktemp -d)"
trap 'rm -r "$tmp"' EXIT
mkdir -p "$tmp/AppIcon.iconset" "$app/Contents/MacOS" "$app/Contents/Resources"
swiftc -D FLOAT_TEST Language.swift Floating.swift FloatingTests.swift -o "$tmp/float-tests"
"$tmp/float-tests"
swiftc Gesture.swift Tests.swift -o "$tmp/tests"
"$tmp/tests"
swift Icon.swift "$tmp/AppIcon.iconset"
iconutil --convert icns "$tmp/AppIcon.iconset" --output "$app/Contents/Resources/AppIcon.icns"
cp Info.plist "$app/Contents/"
cp ../WIRE-LICENSES.txt ../Practice.html "$app/Contents/Resources/"
bash ../wire/deps.sh arm64 x86_64
for arch in arm64 x86_64; do
  d="../dist/tls-$arch"
  clang++ -target "$arch-apple-macos15.0" -Os -std=c++17 -I"$d/include" -I../dist/lz4-1.10.0/lib -c ../wire/wire.cpp -o "$tmp/wire.o"
  swiftc -import-objc-header ../wire/wire.h "$tmp/wire.o" "$d/lz4.o" -L"$d/library" -lmbedtls -lmbedx509 -lmbedcrypto -lc++ -Xlinker -dead_strip -swift-version 5 -target "$arch-apple-macos15.0" -O -whole-module-optimization -file-prefix-map "$PWD"=macos -module-name HoldShot Language.swift Gesture.swift Pointer.swift Transfer.swift Capture.swift Recorder.swift LiveAudio.swift MovieFile.swift App.swift Floating.swift UI.swift -o "$tmp/$arch"
done
lipo -create "$tmp/arm64" "$tmp/x86_64" -output "$app/Contents/MacOS/HoldShot"
xattr -d com.apple.FinderInfo "$app" 2>/dev/null || true
codesign --force --sign - "$app"
codesign --verify --strict --verbose=2 "$app"

#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -r "$tmp"' EXIT
arch=$(uname -m)
bash ../wire/deps.sh "$arch"
d=../dist/tls-$arch
clang++ -target "$arch-apple-macos15.0" -O2 -std=c++17 -I"$d/include" -I../dist/lz4-1.10.0/lib -c ../wire/wire.cpp -o "$tmp/wire.o"
swiftc -D FLOAT_TEST Language.swift Floating.swift FloatingTests.swift -o "$tmp/float-tests"
"$tmp/float-tests"
swiftc Gesture.swift Tests.swift -o "$tmp/test"; "$tmp/test"
for test in MovieTests FreezeTests PreviewTests HUDTests WireTests AudioTests; do
 swiftc -import-objc-header ../wire/wire.h "$tmp/wire.o" "$d/lz4.o" -L"$d/library" -lmbedtls -lmbedx509 -lmbedcrypto -lc++ Language.swift Gesture.swift Transfer.swift Capture.swift MovieFile.swift LiveAudio.swift Recorder.swift "$test.swift" -o "$tmp/$test"
 if [[ "$test" == AudioTests ]]; then
  ffmpeg -v error -f lavfi -i testsrc2=size=640x360:rate=30 -t 6 -c:v libx264 "$tmp/clip.mp4"
  for hz in 440 880; do ffmpeg -v error -f lavfi -i "sine=frequency=$hz:sample_rate=48000" -t 1 -c:a aac "$tmp/$hz.m4a"; done
  ffmpeg -v error -f lavfi -i color=black:size=640x360 -frames:v 1 -c:v libx264 "$tmp/still.mp4"
  "$tmp/$test" "$tmp/clip.mp4" "$tmp/440.m4a" "$tmp/880.m4a" "$tmp/still.mp4"
 else "$tmp/$test"; fi
done
swiftc -D WIRE_WAKE_TEST -import-objc-header ../wire/wire.h "$tmp/wire.o" "$d/lz4.o" -L"$d/library" -lmbedtls -lmbedx509 -lmbedcrypto -lc++ Language.swift Gesture.swift Transfer.swift Capture.swift MovieFile.swift LiveAudio.swift Recorder.swift WakeTests.swift -o "$tmp/wake"
"$tmp/wake"

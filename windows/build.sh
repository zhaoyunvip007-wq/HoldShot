#!/usr/bin/env bash
# Build using an LLVM-MinGW toolchain on macOS, Linux or MSYS2.
set -euo pipefail
cd "$(dirname "$0")"
bin="${TOOLCHAIN:+$TOOLCHAIN/bin/}x86_64-w64-mingw32"
mkdir -p ../dist
tmp="$(mktemp -d)"
trap 'rm -r "$tmp"' EXIT
"$bin-windres" icon.rc -O coff -o "$tmp/icon.o"
"$bin-clang++" -std=c++17 -Wall -Wextra -DUNICODE -D_UNICODE -O2 -municode -mwindows -static -fstack-protector-strong -Wl,--dynamicbase,--nxcompat,--high-entropy-va,--no-insert-timestamp -s app.cpp "$tmp/icon.o" -o ../dist/HoldShot.exe -lmfplat -lmfreadwrite -lmfuuid -lksuser -lcomctl32 -luser32 -lshell32 -ladvapi32 -lgdiplus -ldwmapi -lgdi32 -lole32 -luuid -lwinhttp

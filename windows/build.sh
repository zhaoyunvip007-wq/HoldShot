#!/usr/bin/env bash
# Build using an LLVM-MinGW toolchain on macOS, Linux or MSYS2.
set -euo pipefail
cd "$(dirname "$0")"
bin="${TOOLCHAIN:+$TOOLCHAIN/bin/}x86_64-w64-mingw32"
export PATH="$PATH:${TOOLCHAIN:-}/bin"
bash ../wire/deps.sh win
d=../dist/tls-win
mkdir -p ../dist
tmp="$(mktemp -d)"
trap 'rm -r "$tmp"' EXIT
"$bin-windres" icon.rc -O coff -o "$tmp/icon.o"
"$bin-clang++" -std=c++17 -Wall -Wextra -DUNICODE -D_UNICODE -O2 -municode -mwindows -static -fstack-protector-strong -Wl,--dynamicbase,--nxcompat,--high-entropy-va,--no-insert-timestamp -s -I"$d/include" -I../dist/lz4-1.10.0/lib app.cpp ../wire/wire.cpp "$d/lz4.o" -L"$d/library" -lmbedtls -lmbedx509 -lmbedcrypto -lws2_32 -lbcrypt -ldnsapi -lruntimeobject "$tmp/icon.o" -o ../dist/HoldShot.exe -lmfplat -lmfreadwrite -lmfuuid -lksuser -lcomctl32 -luser32 -lshell32 -ladvapi32 -lgdiplus -ldwmapi -lgdi32 -lole32 -luuid -lwinhttp

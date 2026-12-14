#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p dist
cd dist
download(){
 if [[ ! -f "$1" ]]; then curl -fLsS --retry 3 "$2" -o "$1.tmp"; mv "$1.tmp" "$1"; fi
 if command -v sha256sum >/dev/null; then echo "$3  $1" | sha256sum -c -; else echo "$3  $1" | shasum -a 256 -c -; fi
}
download tls.tar.bz2 https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.8/mbedtls-3.6.8.tar.bz2 bc54b818e87f49c0b3281dd85d24adaede0e63b4e822e3fbd49c005a38b9595b
download lz4.tar.gz https://codeload.github.com/lz4/lz4/tar.gz/refs/tags/v1.10.0 537512904744b35e232912055ccf8ec66d768639ff3abe5788d90d792ec5f48b
[[ -d lz4-1.10.0 ]] || tar xf lz4.tar.gz
for arch in "$@"; do
 d="tls-$arch"
 [[ -f "$d/done" ]] && continue
 mkdir -p "$d"; tar xf tls.tar.bz2 -C "$d" --strip-components 1
 flags="-Os -ffunction-sections -fdata-sections"
 if [[ $arch == win ]]; then
   cc=x86_64-w64-mingw32-clang; ar=x86_64-w64-mingw32-ar
   if ! command -v "$cc" >/dev/null; then cc=gcc; ar=ar; fi
 else
   cc=clang; ar=ar; flags="$flags -target $arch-apple-macos15.0"
 fi
 make -s -j6 -C "$d/library" static CC="$cc" AR="$ar" CFLAGS="$flags"
 "$cc" $flags -c lz4-1.10.0/lib/lz4.c -o "$d/lz4.o"
 touch "$d/done"
done

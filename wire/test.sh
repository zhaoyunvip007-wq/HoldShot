set -eu
cd "$(dirname "$0")/.."
d=dist/tls-$(uname -m)
clang++ -std=c++17 -DHS_TEST -O2 -I$d/include -Idist/lz4-1.10.0/lib wire/test.cpp "$d/lz4.o" -L$d/library -lmbedtls -lmbedx509 -lmbedcrypto -o dist/wire-test
bin="$PWD/dist/wire-test"
cd "$(mktemp -d)"
"$bin"

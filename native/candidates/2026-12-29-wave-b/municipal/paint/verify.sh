#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
headers=$(realpath "$1")
bank=$(realpath "$2")
reg=$(realpath "$3")
printf '%s  %s\n' 87103797ddbd063549cbb092cd750633334c5266749f83653c787cdb33a1a81d "$headers/render.hpp" 78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1 "$bank" | sha256sum -c -
w=$(mktemp -d)
trap 'rm -rf "$w"' EXIT
cp "$headers/render.hpp" "$w/render.hpp"
(cd "$w" && patch -p1 < "$here/render-road-paint.patch")
cmp "$w/render.hpp" "$here/render.hpp"
cp "$here/road-paint.hpp" "$here/test.cpp" "$here/native.cpp" "$w"
cd "$w"
g++ -std=c++17 -O2 test.cpp -o test
./test > unit.log
cmp unit.log "$here/unit.log"
g++ -std=c++17 -O2 -fsanitize=undefined -fno-sanitize-recover=all test.cpp -o unit-san
./unit-san > unit-san.log
cmp unit.log unit-san.log
for mode in opt san; do
 case "$mode" in opt) flags=-O2;; san) flags="-O1 -fsanitize=undefined -fno-sanitize-recover=all";; esac
 g++ -std=c++17 $flags -pthread -I"$headers" native.cpp -o native -lz
 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$bank" ./native > "native-$mode.log" 2>&1
 cmp "native-$mode.log" "$here/native.log"
done
python "$here/source-register-audit.py" "$reg" > source-register.log
cmp source-register.log "$here/source-register.log"
cat unit.log native-opt.log source-register.log

#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"; root=$PWD
sha256sum -c SHA256SUMS
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
for f in aperture-test legacy-view-test; do
 g++ -std=c++17 -O2 "$root/$f.cpp" -o "$f"; ./"$f" > "$f.log"
 done
cmp "$root/unit.log" aperture-test.log;cmp "$root/legacy.log" legacy-view-test.log
g++ -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all "$root/aperture-test.cpp" -o unit-san; ./unit-san > san.log;cmp "$root/unit.log" san.log
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$root/scene/native-bank.bin"
for mode in O2 UBSAN; do
 flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$root/headers")
 if [[ "$mode" = UBSAN ]];then flags+=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);fi
 g++ "${flags[@]}" "$root/native-test.cpp" -lz -o native; ./native > native.log;cmp "$root/native.log" native.log
 for x in *.ppm.gz; do echo "$(gzip -cd "$x"|sha256sum|cut -d' ' -f1)  $x"; done > native-raw.sha256
 cmp "$root/native-raw.sha256" native-raw.sha256
 done
echo VERIFIED

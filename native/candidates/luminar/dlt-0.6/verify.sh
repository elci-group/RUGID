#!/bin/bash
set -euo pipefail
root="$(cd "$(dirname "$0")" && pwd)"; prior="$(cd "$1" && pwd)"
cd "$root";sha256sum -c SHA256SUMS
(cd "$prior";sha256sum -c "$root/prior-source-pins.sha256")
temp="$(mktemp -d)";trap 'rm -rf "$temp"' EXIT
cd "$temp"
for mode in O2 UBSAN;do
 flags=(-pipe -std=c++17 -O2)
 if [[ $mode == UBSAN ]];then flags+=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);fi
 for f in cone-test aperture-test legacy-view-test;do
  g++ "${flags[@]}" -I"$prior" -I"$prior/headers" "$root/$f.cpp" -o unit
  ./unit > unit.log
  case "$f" in cone-test) cmp "$root/cone-test.log" unit.log;; aperture-test) cmp "$root/legacy05.log" unit.log;; legacy-view-test) cmp "$root/legacy04.log" unit.log;; esac
 done
 rm unit
 g++ "${flags[@]}" -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$prior" -I"$prior/headers" "$root/native-cone-test.cpp" -lz -o native
 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$prior/scene/native-bank.bin" ./native > native.log
 cmp "$root/native-cone.log" native.log
 for f in *.ppm.gz; do printf '%s  %s\n' "$(gzip -cd "$f"|sha256sum|cut -d' ' -f1)" "$f";done > raw.sha256
 cmp "$root/raw.sha256" raw.sha256
 rm native *.ppm.gz
done
echo VERIFIED

#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")";root=$PWD
sha256sum -c SHA256SUMS
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
cd "$tmp"
for mode in O2 UBSAN;do
 flags=(-pipe -std=c++17 -O2)
 if [[ "$mode" = UBSAN ]];then flags+=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);fi
 for f in sided-test cone-test aperture-test legacy-view-test;do
  g++ "${flags[@]}" "$root/$f.cpp" -o unit
  ./unit > unit.log
  case "$f" in sided-test) cmp "$root/sided-unit.log" unit.log;; cone-test) cmp "$root/legacy06-unit.log" unit.log;; aperture-test) cmp "$root/aperture-test.log" unit.log;; legacy-view-test) cmp "$root/legacy-view-test.log" unit.log;; esac
 done
 rm unit
 g++ "${flags[@]}" -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$root/headers" "$root/native-sided-test.cpp" -lz -o native
 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$root/scene/native-bank.bin" ./native > native.log
 cmp "$root/native-sided.log" native.log
 for f in *.ppm.gz;do printf '%s  %s\n' "$(gzip -cd "$f"|sha256sum|cut -d' ' -f1)" "$f";done > raw.sha256
 cmp "$root/raw.sha256" raw.sha256
 rm native *.ppm.gz
done
echo VERIFIED

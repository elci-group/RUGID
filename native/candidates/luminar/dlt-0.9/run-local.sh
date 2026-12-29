#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
old=/tmp/rugid-dlt-sparse-0845
for mode in O2 UBSAN; do
 flags=(-pipe -std=c++17 -O2)
 if [[ "$mode" = UBSAN ]];then flags+=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);fi
 for t in sided-test cone-test aperture-test legacy-view-test sparse-test sky-test sky-reference; do
  g++ "${flags[@]}" "$t.cpp" -o unit
  ./unit >unit.log
  if [[ "$t" = sky-* ]];then cmp "$t.log" unit.log;else cmp "$old/$t.log" unit.log;fi
  printf '%s %s exact\n' "$mode" "$t"
 done
 rm -f unit unit.log
done
g++ -pipe -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Iheaders native-sky-test.cpp -lz -o native-san
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/native-bank.bin" ./native-san >native-san.log
cmp native-sky.log native-san.log
for f in *.ppm.gz;do printf '%s  %s\n' "$(gzip -cd "$f"|sha256sum|cut -d' ' -f1)" "$f";done >raw-san.sha256
cmp raw.sha256 raw-san.sha256
echo 'Native UBSan exact'

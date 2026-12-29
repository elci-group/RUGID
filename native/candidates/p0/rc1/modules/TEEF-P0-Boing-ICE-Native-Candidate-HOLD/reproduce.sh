#!/bin/bash
set -euo pipefail
D=$(cd "$(dirname "$0")" && pwd)
B=${1:-/tmp/hh-rebuild-1424/stage05}
P=${2:-/tmp/powertrain-pilot05}
O=${3:?new output dir required}
mkdir -p "$O"
F=(-std=c++17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$B/source" -I"$B/source/headers")
for spec in native ubsan;do
 extra=();[ "$spec" = native ]||extra=(-fsanitize=undefined -fno-sanitize-recover=all)
 g++ "${F[@]}" "${extra[@]}" "$D/integration-test.cpp" "$B/source/boing/boing.cpp" -I"$B/source" -pthread -lz -o "$O/$spec"
 (cd "$B/vfs"; "$O/$spec" mapped "$O/$spec.wav" >"$O/$spec-mapped.csv" 2>"$O/$spec-mapped.log"; "$O/$spec" split >"$O/$spec-split.csv" 2>"$O/$spec-split.log")
done
for s in mapped split;do cmp "$O/native-$s.csv" "$O/ubsan-$s.csv";cmp "$O/native-$s.log" "$O/ubsan-$s.log";cmp "$D/$s.csv" "$O/native-$s.csv";done
cmp "$O/native.wav" "$O/ubsan.wav";cmp "$D/crank.wav" "$O/native.wav"
g++ "${F[@]}" "$D/regression.cpp" "$B/source/boing/boing.cpp" -pthread -lz -o "$O/regression"
(cd "$B/vfs"; "$O/regression" course.txt 120 >"$O/old.csv" 2>"$O/old.log")
cmp "$O/old.csv" "$P/proof/rally-p05.csv";cmp "$O/old.log" "$P/proof/rally-p05.log"
g++ "${F[@]}" "$D/bus-regression.cpp" "$B/source/boing/boing.cpp" -pthread -lz -o "$O/bus"
for s in turn split reverse full empty nearfull nearempty;do "$O/bus" "$s" >"$O/bus-$s.csv" 2>"$O/bus-$s.log";cmp "$O/bus-$s.csv" "$P/proof/$s.csv";cmp "$O/bus-$s.log" "$P/proof/$s.log";done
g++ "${F[@]}" -DTEEF_P0_ABI_TEST "$D/browser.cpp" "$D/abi-test.cpp" "$B/source/boing/boing.cpp" -pthread -lz -o "$O/abi"
(cd "$B/vfs"; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=rally-texmat.bin TEEF_HATCH_TIRE_NORMAL=tire-normal.bin "$O/abi" >"$O/abi.log" 2>"$O/abi.stderr")
cmp "$D/abi.log" "$O/abi.log";cmp "$D/abi.stderr" "$O/abi.stderr"
g++ -std=c++17 -O2 "$D/source-curve.cpp" -o "$O/curve"
(cd "$D"; "$O/curve" >"$O/curve.csv"; cmp "$D/curve.csv" "$O/curve.csv"; python independent.py)

#!/bin/bash
set -euo pipefail
D=$(realpath "$(dirname "$0")"); A=$(realpath "$1"); B=$(realpath "$2"); O=$(realpath -m "$3")
test ! -e "$O"; mkdir "$O"
F=(-std=c++17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$B/source" -I"$B/source/headers")
mkdir "$O/patch"; cp "$A/source/"{race.hpp,browser.cpp} "$O/patch/"
(cd "$O/patch";patch --fuzz=0 -p1 <"$D/transmission.patch";for f in race.hpp browser.cpp ice-transmission.hpp;do cmp "$f" "$D/$f";done)
(cd "$B";sha256sum -c "$D/dependency-member-pins.sha256")
for mode in native ubsan;do
  extra=();[ "$mode" = native ]||extra=(-fsanitize=undefined -fno-sanitize-recover=all)
  for f in mapped-test shift-test;do g++ "${F[@]}" "${extra[@]}" "$D/$f.cpp" "$B/source/boing/boing.cpp" -pthread -lz -o "$O/$mode-$f"; done
  (cd "$B/vfs"; for s in mapped split;do "$O/$mode-mapped-test" "$s" >"$O/$mode-$s.csv" 2>"$O/$mode-$s.log";done)
  "$O/$mode-shift-test" >"$O/$mode-shift.csv" 2>"$O/$mode-shift.log"
done
for s in mapped split shift;do
 for ext in csv log;do cmp "$O/native-$s.$ext" "$O/ubsan-$s.$ext";cmp "$D/$s.$ext" "$O/native-$s.$ext";done
done
g++ "${F[@]}" -DTEEF_P0_ABI_TEST "$D/browser.cpp" "$D/transmission-abi-test.cpp" "$B/source/boing/boing.cpp" -pthread -lz -o "$O/abi"
(cd "$B/vfs";TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=rally-texmat.bin TEEF_HATCH_TIRE_NORMAL=tire-normal.bin "$O/abi" >"$O/abi.log" 2>"$O/abi.stderr")
cmp "$D/abi.log" "$O/abi.log"; cmp "$D/abi.stderr" "$O/abi.stderr"
for name in regression integration-test controlled-test bus-regression;do
 g++ "${F[@]}" "$D/$name.cpp" "$B/source/boing/boing.cpp" -pthread -lz -o "$O/$name"
done
(cd "$B/vfs";
 "$O/regression" course.txt 120 >"$O/current-race.csv" 2>"$O/current-race.log"
 "$O/integration-test" mapped "$O/current-crank.wav" >"$O/current-ice-mapped.csv" 2>"$O/current-ice-mapped.log"
 "$O/integration-test" split >"$O/current-ice-split.csv" 2>"$O/current-ice-split.log"
 "$O/controlled-test" mapped "$O/native-assist.wav" >"$O/native-assist-mapped.csv" 2>"$O/native-assist-mapped.log"
 "$O/controlled-test" split >"$O/native-assist-split.csv" 2>"$O/native-assist-split.log")
for s in turn split reverse full empty nearfull nearempty;do "$O/bus-regression" "$s" >"$O/current-bus-$s.csv" 2>"$O/current-bus-$s.log";done
(cd "$O";grep ' current-' "$A/evidence/legacy-pair-hashes.sha256"|sha256sum -c)
for f in "$O"/native-assist*;do cmp "$f" "$A/evidence/$(basename "$f")";done
(cd "$D";python independent.py)
echo "PASS all transmission proofs / prior exact regressions"

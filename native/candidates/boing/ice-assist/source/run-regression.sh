#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
F=(-std=c++17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$PWD/base/source" -I"$PWD/base/source/headers")
for prefix in baseline current;do
 B=. ; [ "$prefix" != baseline ] || B=baseline
 for src in regression bus-regression integration-test;do
  g++ "${F[@]}" "$B/$src.cpp" base/source/boing/boing.cpp -pthread -lz -o "$prefix-$src"
 done
 (cd base/vfs; "../../$prefix-regression" course.txt 120 >"../../evidence/$prefix-race.csv" 2>"../../evidence/$prefix-race.log")
 for s in turn split reverse full empty nearfull nearempty;do
  "./$prefix-bus-regression" "$s" >"evidence/$prefix-bus-$s.csv" 2>"evidence/$prefix-bus-$s.log"
 done
 (cd base/vfs; "../../$prefix-integration-test" mapped "../../evidence/$prefix-crank.wav" >"../../evidence/$prefix-ice-mapped.csv" 2>"../../evidence/$prefix-ice-mapped.log"; "../../$prefix-integration-test" split >"../../evidence/$prefix-ice-split.csv" 2>"../../evidence/$prefix-ice-split.log")
done
for x in evidence/baseline-*;do cmp "$x" "${x/baseline-/current-}"; done
cmp evidence/current-race.csv old.csv
cmp evidence/current-race.log old.log
cmp evidence/current-ice-mapped.csv mapped.csv
cmp evidence/current-ice-mapped.log mapped.log
cmp evidence/current-ice-split.csv split.csv
cmp evidence/current-ice-split.log split.log
cmp evidence/current-crank.wav crank.wav
echo "PASS baseline and current legacy/ICE/7 electric bus scenarios all CSV/log/PCM byte exact"

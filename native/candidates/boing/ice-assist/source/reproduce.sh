#!/bin/bash
# Usage: ./reproduce.sh <Stage03 native WASM archive> <Stage04 overlay archive> <new scratch dir>
set -euo pipefail
D=$(cd "$(dirname "$0")" && pwd); B=$(realpath "$1"); O=$(realpath "$2"); W="$3"
test ! -e "$W" || { echo "Use new scratch location"; exit 2; }
mkdir -p "$W"; W=$(realpath "$W")
test "$(sha256sum "$B"|cut -d' ' -f1)" = 0b4310c2d1cbb3147f10180737d8da75e49018fceec12fc1b1a41f95d690c366
test "$(sha256sum "$O"|cut -d' ' -f1)" = 9656434b836eb52748f42091af64c245097a71dd19cce773b57eb65b347990e0
unzip -q "$B" -d "$W/base"; unzip -q "$O" -d "$W/overlay"
(cd "$W/base"; sha256sum -c SHA256SUMS)
cp "$W/overlay/overlay/source/"{browser.cpp,car2.hpp,render.hpp,route-surfaces.hpp} "$W/base/source/"
cp "$W/overlay/overlay/vfs/assets/hackney-31.texmat" "$W/base/vfs/assets/"
(cd "$W/base"; sha256sum -c "$D/dependency-member-pins.sha256")
cp -a "$D/." "$W/"; mkdir "$W/evidence"; cd "$W"
mkdir patch-check; cp baseline/{race.hpp,ice-native.hpp,browser.cpp} patch-check/
(cd patch-check; patch --fuzz=0 -p1 < ../controlled-ice.patch; for n in race.hpp ice-native.hpp browser.cpp ice-control.hpp; do cmp "$n" "../$n"; done)
./run-regression.sh
F=(-std=c++17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$PWD/base/source" -I"$PWD/base/source/headers")
for spec in native ubsan;do
 extra=();[ "$spec" = native ]||extra=(-fsanitize=undefined -fno-sanitize-recover=all)
 g++ "${F[@]}" "${extra[@]}" controlled-test.cpp base/source/boing/boing.cpp -pthread -lz -o "controlled-$spec"
 (cd base/vfs; "../../controlled-$spec" mapped "../../evidence/$spec-assist.wav" >"../../evidence/$spec-assist-mapped.csv" 2>"../../evidence/$spec-assist-mapped.log"; "../../controlled-$spec" split >"../../evidence/$spec-assist-split.csv" 2>"../../evidence/$spec-assist-split.log")
 g++ "${F[@]}" "${extra[@]}" envelope-test.cpp base/source/boing/boing.cpp -pthread -lz -o "envelope-$spec"
 "./envelope-$spec" >"evidence/$spec-envelope.log" 2>&1
done
for f in evidence/native-*;do cmp "$f" "${f/native-/ubsan-}";done
for f in evidence/native-*;do cmp "$f" "$D/../evidence/$(basename "$f")";done
for spec in old assist; do
 testfile=abi-test.cpp;[ "$spec" = old ]||testfile=assist-abi-test.cpp
 g++ "${F[@]}" -DTEEF_P0_ABI_TEST browser.cpp "$testfile" base/source/boing/boing.cpp -pthread -lz -o "$spec-abi"
 (cd base/vfs; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=rally-texmat.bin TEEF_HATCH_TIRE_NORMAL=tire-normal.bin "../../$spec-abi" > "../../evidence/$spec-abi.log" 2>"../../evidence/$spec-abi.stderr")
done
cmp abi.log evidence/old-abi.log;cmp abi.stderr evidence/old-abi.stderr
cmp "$D/../evidence/assist-abi.log" evidence/assist-abi.log
cmp "$D/../evidence/assist-abi.stderr" evidence/assist-abi.stderr
echo "PASS clean reproduction, exact native route, grip envelope, legacy modes and paired ABI"

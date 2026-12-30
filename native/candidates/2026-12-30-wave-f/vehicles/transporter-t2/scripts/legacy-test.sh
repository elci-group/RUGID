#!/bin/sh
set -eu
R=$(CDPATH='' cd -- "$(dirname "$0")/.." && pwd);cd "$R"
OLD=/tmp/car1000-wave07-agent; BASE=/tmp/car1000-wave03-stock
sha256sum -c native/dependency-pins.sha256 >/dev/null
for tag in before after; do
 if [ "$tag" = before ];then I=$OLD/native/adapter;else I=$R/native/adapter;fi
 g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$I" -Idep/paint/src -Idep/scene/source -Idep/scene/source/adapters -Idep/scene/source/headers scripts/legacy-test.cpp -lz -o native/regression-$tag
 for nm in Sprinter CitroenC3;do
 if [ "$nm" = Sprinter ];then P=$OLD/native;else P=$BASE/native;fi
 (cd "$P"; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$R/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$P" "$R/native/regression-$tag" "$nm") >QA/legacy-$tag-$nm.log
 done
done
for nm in Sprinter CitroenC3;do cmp QA/legacy-before-$nm.log QA/legacy-after-$nm.log;done

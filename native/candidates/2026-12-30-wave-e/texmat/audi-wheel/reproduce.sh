#!/usr/bin/env bash
set -euo pipefail
P="$(realpath "${1:?path to exact recovered car1000-wave04-agent source tree}")"
D="$(cd "$(dirname "$0")" && pwd)"
cd "$D"
python3 cook.py "$P" "$D"
python3 patch.py "$P" "$D"
mkdir -p old
cp probe.cpp old/probe.cpp
incs=(-I"$P/dep/paint/src" -I"$P/dep/scene/source" -I"$P/dep/scene/source/adapters" -I"$P/dep/scene/source/headers")
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${flags[@]}" -DCANDIDATE -I. "${incs[@]}" probe.cpp -lz -o candidate
g++ "${flags[@]}" -I"$P/native/adapter" "${incs[@]}" old/probe.cpp -lz -o original
ln -sf "$P/native/AudiA2.meshz" .
ln -sf "$P/native/AudiA2.paint" .
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$P/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$D"
./candidate AudiA2-wheel-normal.bin yes images | tee native.log
ulimit -c 0
python3 verify.py "$P" | tee verify.log
python3 review.py

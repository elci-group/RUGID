#!/usr/bin/env bash
set -euo pipefail
P="$(realpath "${1:?path to recovered C0579 tree}")"
D="$(cd "$(dirname "$0")" && pwd)"
cd "$P"; sha256sum -c "$D/dependencies.sha256"; cd "$D"
export PYTHONDONTWRITEBYTECODE=1
python3 cook.py "$P" "$D"
python3 independent.py "$P" "$D" > independent-source.json
python3 patch.py "$P" "$D"
mkdir -p old; cp probe.cpp old/probe.cpp
incs=(-I"$P/dep/paint/src" -I"$P/dep/scene/source" -I"$P/dep/scene/source/adapters" -I"$P/dep/scene/source/headers")
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${flags[@]}" -DCANDIDATE -I. "${incs[@]}" probe.cpp -lz -o candidate
g++ "${flags[@]}" -I"$P/native/adapter" "${incs[@]}" old/probe.cpp -lz -o original
ln -sf "$P/native/Sprinter.meshz" .
ln -sf "$P/native/Sprinter.paint" .
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$P/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$D"
./candidate Sprinter-tyre-texmat.bin yes images | tee native.log
ulimit -c 0
python3 verify.py "$P" | tee verify.log
g++ "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all -DCANDIDATE -I. "${incs[@]}" probe.cpp -lz -o sanitizer
./sanitizer Sprinter-tyre-texmat.bin yes no | tee sanitizer.log
cmp native.log sanitizer.log
python3 review.py

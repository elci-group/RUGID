#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
: "${SOL_ROOT:?Set SOL_ROOT to verified recovered SOL merge source/assets}"
SOL_ROOT="$(realpath "$SOL_ROOT")"
echo "7055e471cbfcdc2c629c86364cd0852b45c0390e16e5123b166ffe3a8330376b  $SOL_ROOT/merged/render.hpp" | sha256sum -c -
echo "78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1  $SOL_ROOT/source-assets/native-bank.bin" | sha256sum -c -
mkdir -p build/adapter proof
cp "$SOL_ROOT/merged/render.hpp" build/adapter/render.hpp
patch -d build/adapter -p1 --fuzz=0 <adapter/submacro-render.patch
ln -sfn "$SOL_ROOT/source-assets" assets
FLAGS=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${FLAGS[@]}" -Ibuild/adapter -Iinclude -I"$SOL_ROOT/merged" -I"$SOL_ROOT/base" tests/host.cpp -lz -o build/host
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$SOL_ROOT/source-assets/native-bank.bin" build/host | tee proof/host.log
g++ "${FLAGS[@]}" -I"$SOL_ROOT/merged" -I"$SOL_ROOT/base" tests/host-original.cpp -lz -o build/host-original
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$SOL_ROOT/source-assets/native-bank.bin" build/host-original
cmp proof/native-original.ppm proof/native-dry.ppm
sha256sum proof/native-original.ppm proof/native-dry.ppm >proof/original-compare.sha256

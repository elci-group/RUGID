#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
: "${SOL_BASE:?path to exact historical base headers}"
: "${SOL_MERGED:?path to SOL merged header dir}"
: "${SOL_ASSETS:?path to original asset directory}"
printf '%s  %s\n' 7055e471cbfcdc2c629c86364cd0852b45c0390e16e5123b166ffe3a8330376b "$SOL_MERGED/render.hpp" | sha256sum -c -
printf '%s  %s\n' 78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1 "$SOL_ASSETS/native-bank.bin" | sha256sum -c -
mkdir -p build proof
cp "$SOL_MERGED/render.hpp" build/render.hpp
patch build/render.hpp patch/fabric-render.patch
ln -sfn "$SOL_ASSETS" assets
g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Ibuild -Iinclude -Ineural -I"$SOL_MERGED" -I"$SOL_BASE" tests/native.cpp -lz -o build/native
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$SOL_ASSETS/native-bank.bin" build/native | tee proof/native.log
printf 'corrupted bank\n' >build/corrupt.bin
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/build/corrupt.bin" build/native absent | tee proof/native-bad-bank.log
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/build/missing.bin" build/native absent | tee proof/native-missing-bank.log

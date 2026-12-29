#!/usr/bin/env bash
set -euo pipefail
R=/tmp/bmw-e82-1531/old/native-overlay
sha256sum -c source-pins.sha256
python cook.py
g++ -std=c++17 -O2 test.cpp -o test
./test
g++ -std=gnu++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$R" native.cpp -lz -o native
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/isolated-edge-texmat.bin" ./native 0
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/isolated-edge-texmat.bin" ./native 1

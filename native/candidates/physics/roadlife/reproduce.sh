#!/usr/bin/env bash
set -euo pipefail
F=/tmp/elbio-fox-wave08
R=/tmp/bmw-e82-1531/old/native-overlay
sha256sum -c source-pins.sha256
g++ -std=c++17 -O2 test.cpp -o test
./test
g++ -std=c++17 -O2 fox-test.cpp -lcrypto -o fox-test
./fox-test "$F/native-smooth.tri"
g++ -std=gnu++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$R" native-probe.cpp -lz -lcrypto -o native-probe
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$F/fox-isolated-texmat.bin" ./native-probe "$F/native-smooth.tri"

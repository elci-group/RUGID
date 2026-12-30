#!/bin/sh
set -eu
MUNICIPAL=${MUNICIPAL:-/tmp/municipal-wave04}
MESH=${MESH:-/tmp/rugid-retina-mesh-astra}
g++ -std=c++17 -pipe -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$MUNICIPAL" -I"$MUNICIPAL/historical" -I"$MESH" native.cpp -lcrypto -lz -o native

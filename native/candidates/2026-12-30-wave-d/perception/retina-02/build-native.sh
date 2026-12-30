#!/bin/sh
set -eu
MUNICIPAL=${MUNICIPAL:-/tmp/municipal-wave04}
RETINA=${RETINA:-/tmp/rugid-retina-astra}
g++ -std=c++17 -pipe -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$MUNICIPAL" -I"$MUNICIPAL/historical" -I"$RETINA" native.cpp -lcrypto -lz -o native

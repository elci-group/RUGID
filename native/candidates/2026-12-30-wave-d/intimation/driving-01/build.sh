#!/bin/sh
set -eu
BASE=${BASE:-/tmp/rugid-obstacle-v013}
PREV=${PREV:-/tmp/rugid-movement-v010-astra}
BOING=${BOING:-/tmp/f1-2014-wave06}
g++ -std=c++17 -pipe -O2 -I"$BASE/patched" -I/tmp/rugid-movement-v012-astra/patched -I. -I"$BASE" -I"$PREV/patched" -I"$PREV" -I/tmp/sol-merge-1515/merged -I/tmp/sol-merge-1515/base -I"$BOING" driving.cpp "$BOING/boing.cpp" -lz -o driving

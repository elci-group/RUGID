#!/bin/sh
set -eu
BASE=${BASE:-/tmp/rugid-obstacle-v013}
PREV=${PREV:-/tmp/rugid-movement-v010-astra}
RUGID_MERGED=${RUGID_MERGED:-/tmp/sol-merge-1515/merged}
RUGID_BASE=${RUGID_BASE:-/tmp/sol-merge-1515/base}
g++ -std=c++17 -pipe -O2 -I"$BASE/patched" -I/tmp/rugid-movement-v012-astra/patched -I. -I"$BASE" -I"$PREV/patched" -I"$PREV" -I"$RUGID_MERGED" -I"$RUGID_BASE" survival.cpp -lz -o survival

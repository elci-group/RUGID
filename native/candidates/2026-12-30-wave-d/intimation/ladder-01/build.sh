#!/bin/sh
set -eu
PREV=${PREV:-/tmp/rugid-movement-v010-astra}
RUGID_MERGED=${RUGID_MERGED:-/tmp/sol-merge-1515/merged}
RUGID_BASE=${RUGID_BASE:-/tmp/sol-merge-1515/base}
s=$1
${CXX:-g++} -std=c++17 -pipe -O2 -Ipatched -I"$PREV/patched" -I"$PREV" -I"$RUGID_MERGED" -I"$RUGID_BASE" "$s.cpp" -lz -o "$s"

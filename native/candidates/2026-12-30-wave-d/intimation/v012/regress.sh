#!/bin/bash
set -euo pipefail
D="$(pwd)"; PREV=${PREV:-/tmp/rugid-movement-v010-astra}; OLD=${OLD:-/tmp/rugid-movement-v011-astra}
. "$PREV/env.sh"
for rev in 011 012; do
 if [ "$rev" = 011 ];then H="$OLD";def=();else H="$D";def=(-DV012);fi
 ${CXX:-g++} -std=c++17 -pipe -O2 "${def[@]}" -I"$H/patched" -I"$H" -I"$PREV/patched" -I"$PREV" -I"${RUGID_MERGED:-/tmp/sol-merge-1515/merged}" -I"${RUGID_BASE:-/tmp/sol-merge-1515/base}" regression.cpp -lz -o "off-$rev"
 "./off-$rev" 2>"off-$rev.log" | sha256sum > "off-$rev.sha256"
done
cmp off-011.sha256 off-012.sha256

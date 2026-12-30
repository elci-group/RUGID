#!/bin/sh
set -eu
: "${RUGID_MERGED:?Specify pinned merged renderer}"
: "${RUGID_BASE:?Specify pinned historical base renderer}"
src=${1:?capture010, native-compare, native-balance-check, balance-guard, turn-probe, legacy-check}
case "$src" in capture010|native-compare|native-balance-check|balance-guard|turn-probe|legacy-check|balance-probe) ;; *) exit 2 ;; esac
${CXX:-g++} -std=c++17 -pipe -O2 -Ipatched -I"$RUGID_MERGED" -I"$RUGID_BASE" "$src.cpp" -lz -o "$src"

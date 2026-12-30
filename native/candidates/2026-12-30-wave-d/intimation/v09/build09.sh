#!/bin/sh
set -eu
: "${RUGID_MERGED:?Specify pinned native renderer include directory}"
: "${RUGID_BASE:?Specify pinned historical base directory}"
src=${1:?capture09, native-turn-check, turn-guard, sensory-check, legacy-check}
case "$src" in capture09|native-turn-check|turn-guard|sensory-check|legacy-check|turn-probe) ;; *) exit 2 ;; esac
${CXX:-g++} -std=c++17 -pipe -O2 -Ipatched -I"$RUGID_MERGED" -I"$RUGID_BASE" "$src.cpp" -lz -o "$src"

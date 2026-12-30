#!/bin/sh
set -eu
: "${RUGID_MERGED:?Specify pinned native renderer merged directory}"
: "${RUGID_BASE:?Specify pinned native renderer base directory}"
src=${1:?capture08, sensory-check, native-sensor-check, sensory-guard, knee-check, legacy-check}
case "$src" in capture08|sensory-check|native-sensor-check|sensory-guard|knee-check|legacy-check) ;; *) exit 2 ;; esac
${CXX:-g++} -std=c++17 -pipe -O2 -Ipatched -I"$RUGID_MERGED" -I"$RUGID_BASE" "$src.cpp" -lz -o "$src"

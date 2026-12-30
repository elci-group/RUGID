#!/bin/sh
# Run from expanded 0.5 candidate directory after applying its renderer patch.
set -eu
: "${RUGID_MERGED:?Specify the pinned native renderer include directory.}"
: "${RUGID_BASE:?Specify its historical base include directory.}"
src=${1:?capture, native-check, legacy-check, contact-check, or lod-check}
case "$src" in capture|native-check|legacy-check|contact-check|lod-check) ;; *) exit 2 ;; esac
${CXX:-g++} -std=c++17 -pipe -O2 -Ipatched -I"$RUGID_MERGED" -I"$RUGID_BASE" "$src.cpp" -lz -o "$src"

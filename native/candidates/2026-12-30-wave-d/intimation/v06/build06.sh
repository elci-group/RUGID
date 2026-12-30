#!/bin/sh
set -eu
: "${RUGID_MERGED:?Specify the pinned native renderer include directory.}"
: "${RUGID_BASE:?Specify its historical base include directory.}"
src=${1:?capture06, native-ground-check, guard-check, contact-check, legacy-check}
case "$src" in capture06|native-ground-check|guard-check|contact-check|legacy-check) ;; *) exit 2 ;; esac
${CXX:-g++} -std=c++17 -pipe -O2 -Ipatched -I"$RUGID_MERGED" -I"$RUGID_BASE" "$src.cpp" -lz -o "$src"

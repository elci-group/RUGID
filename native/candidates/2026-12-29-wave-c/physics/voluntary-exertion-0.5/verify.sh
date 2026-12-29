#!/bin/sh
set -eu
cd "$(dirname "$0")"
test $# -eq 1
mkdir -p proof
B=$(mktemp -d)
trap 'rm -rf "$B"' EXIT HUP INT TERM
printf '%s  %s\n' 6fb8f4cd0e8c6f3964f5eda98bb7742adebebcf9884f5d8f10835eb8fc9bebe6 "$1" | sha256sum -c -
printf '%s  %s\n' d49c04b0ca4406af54cc2e30ce53f645a6d616056aec5e938b6e0bb5bb91e2bd include/rugid/submacro_pool.hpp | sha256sum -c -
for f in biology.hpp body-state.hpp catalog.hpp soft.hpp trauma.hpp; do unzip -p "$1" "TraumaBio/$f" > "$B/$f"; done
P="$(pwd)/legacy-pins.sha256"; (cd "$B" && sha256sum -c "$P")
CXX=${CXX:-g++}
$CXX -std=c++17 ${CXXFLAGS:--O2} -pthread -Iinclude tests/test.cpp -o "$B/test"
"$B/test"
$CXX -std=c++17 ${CXXFLAGS:--O2} -pthread -Iinclude -Iadapter -I"$B" tests/legacy.cpp -o "$B/legacy"
"$B/legacy"

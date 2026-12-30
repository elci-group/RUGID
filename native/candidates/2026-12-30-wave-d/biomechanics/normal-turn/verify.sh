#!/bin/sh
set -eu
cd "$(dirname "$0")"
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
for mode in normal ubsan;do
 if [ "$mode" = normal ];then flags=-O2;else flags="-O1 -fsanitize=undefined -fno-sanitize-recover=undefined";fi
 ${CXX:-c++} -std=c++17 $flags -ffp-contract=off -Iinclude tests/test.cpp -o "$B/test"; "$B/test" >"$B/$mode";cat "$B/$mode"
done
cmp "$B/normal" "$B/ubsan"

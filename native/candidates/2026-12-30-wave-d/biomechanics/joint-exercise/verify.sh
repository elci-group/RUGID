#!/bin/sh
set -eu
cd "$(dirname "$0")"
printf '%s  %s\n' 5cce640fed14df390483151ef1fce269c105eb0f2f7bb3e0c2af8429ce87ae2e include/rugid/trauma_exertion.hpp d49c04b0ca4406af54cc2e30ce53f645a6d616056aec5e938b6e0bb5bb91e2bd include/rugid/submacro_pool.hpp | sha256sum -c -
B=$(mktemp -d); trap 'rm -rf "$B"' EXIT
for mode in normal ubsan;do
 if [ "$mode" = normal ];then flags=-O2;else flags="-O1 -fsanitize=undefined -fno-sanitize-recover=undefined";fi
 ${CXX:-c++} -std=c++17 $flags -ffp-contract=off -pthread -Iinclude tests/joint_exercise_test.cpp -o "$B/test"; "$B/test" >"$B/$mode"; cat "$B/$mode"
done
cmp "$B/normal" "$B/ubsan"

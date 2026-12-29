#!/bin/sh
set -eu
TEXMAT="$(realpath "$1")"
cd "$(dirname "$0")"
echo "73010db1803e5d1883db0018eaca29951167f083166c223665f8c4b29f58a86e  $TEXMAT" | sha256sum -c -
echo "57f074403edcb323fd7449d44ae54600d881cad00b1c7829b7c1f7725752a595  boing-original.cpp" | sha256sum -c -
mkdir -p reproduce
g++ -std=c++17 -O2 -Wall -Wextra f1sim.cpp boing.cpp -o reproduce/f1sim
g++ -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all f1sim.cpp boing.cpp -o reproduce/f1sim-ubsan
g++ -std=c++17 -O2 tests.cpp boing.cpp -o reproduce/tests
reproduce/tests > reproduce/tests.log
cmp tests.log reproduce/tests.log
for p in 2026-model:26model 2022-scenario:22; do
 ./reproduce/f1sim geometry-${p%:*}.txt "$TEXMAT" reproduce/run${p#*:} >reproduce/native${p#*:}.log
 ./reproduce/f1sim-ubsan geometry-${p%:*}.txt "$TEXMAT" reproduce/ubsan${p#*:} >reproduce/ubsan${p#*:}.log
 cmp native${p#*:}.log reproduce/native${p#*:}.log
 cmp reproduce/native${p#*:}.log reproduce/ubsan${p#*:}.log
 for k in dry.csv wet.csv aero.csv track.obj; do
 cmp run${p#*:}-$k reproduce/run${p#*:}-$k
 cmp reproduce/run${p#*:}-$k reproduce/ubsan${p#*:}-$k
 done
done
echo "PASS exact reference and UBSan"

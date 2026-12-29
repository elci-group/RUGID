#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build proof
FLAGS=(-std=c++17 -pthread -Wall -Wextra -Werror -Iinclude)
for t in executor laminate; do
  g++ "${FLAGS[@]}" -O2 "tests/$t.cpp" -o "build/$t"
  "build/$t" | tee "proof/$t.log"
  g++ "${FLAGS[@]}" -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -fno-sanitize-recover=all -no-pie "tests/$t.cpp" -o "build/$t-san"
  ASAN_OPTIONS=detect_leaks=0 "build/$t-san" > "proof/$t-san.log"
  cmp "proof/$t.log" "proof/$t-san.log"
done
# Run timing without concurrent build jobs; never assert wall-clock thresholds.
build/executor bench | tee proof/bench.log

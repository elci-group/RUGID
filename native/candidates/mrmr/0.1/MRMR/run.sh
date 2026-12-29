#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
build=$(mktemp -d)
trap 'rm -rf "$build"' EXIT
flags=(-std=c++17 -Wall -Wextra -Werror)
for program in test loopback pressure; do
  g++ "${flags[@]}" -O2 "$program.cpp" -o "$build/$program"
  "$build/$program" | tee "$program.log"
done
if [[ ${SAN:-0} = 1 ]]; then
  g++ "${flags[@]}" -O1 -fsanitize=address,undefined -fno-sanitize-recover=all test.cpp -o "$build/check"
  ASAN_OPTIONS=detect_leaks=0 "$build/check" | tee sanitizer.log
fi
if [[ ${BENCH:-0} = 1 ]]; then
  g++ "${flags[@]}" -O3 bench.cpp -o "$build/bench"
  "$build/bench" | tee bench.csv
fi

#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p build proof
FLAGS=(-std=c++17 -pthread -Wall -Wextra -Werror -Iinclude)
g++ "${FLAGS[@]}" -O2 tests/test.cpp -o build/core
build/core | tee proof/test.log
g++ "${FLAGS[@]}" -O2 tests/stress.cpp -o build/stress
build/stress | tee proof/stress.log
g++ "${FLAGS[@]}" -O1 -g -fsanitize=undefined -fno-sanitize-recover=all tests/test.cpp -o build/core-ubsan
build/core-ubsan > proof/ubsan.log
diff -u proof/test.log proof/ubsan.log

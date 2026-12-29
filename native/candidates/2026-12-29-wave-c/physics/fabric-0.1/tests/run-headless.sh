#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
mkdir -p build proof
g++ -std=c++17 -O2 -Wall -Wextra -Iinclude tests/fabric.cpp -o build/fabric
build/fabric | tee proof/physics.log
g++ -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all -Iinclude tests/fabric.cpp -o build/fabric-ubsan
build/fabric-ubsan >proof/physics-ubsan.log
cmp proof/physics.log proof/physics-ubsan.log
g++ -std=c++17 -O2 -Iinclude -Ineural tests/neural.cpp -o build/neural
build/neural | tee proof/neural-native.log

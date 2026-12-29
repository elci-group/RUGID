#!/bin/sh
set -eu
# Source-only checkpoint: rebuild the project's original synthetic data before Fabric tests.
cd "$(dirname "$0")"
ROOT="$PWD"; : "${CXX:=g++}"
(
 cd "$ROOT/physics/fabric-0.1"; mkdir -p build neural
 "$CXX" -std=c++17 -O2 -Iinclude tests/train-data.cpp -o build/train-data
 build/train-data
 printf '%s  %s\n' f287c6e7a35f3abb16e4ce59f1d518513a52c12171b12f7d0e95f5ea9e0d4481 neural/synthetic.bin | sha256sum -c -
 bash tests/run-headless.sh
)
(cd "$ROOT/physics/submacro-0.2"; bash verify.sh; bash verify-02.sh)
# The optional voluntary-exercise compatibility test requires an authorized prior source package:
if [ "$#" -eq 1 ]; then
 (cd "$ROOT/physics/voluntary-exertion-0.5"; sh verify.sh "$1")
fi

#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
B=${TEEF_BASE:-/tmp/p0-boing06/base}
g++ -std=c++17 -O2 test.cpp boing-loaded.cpp -o terra-test;./terra-test
g++ -std=c++17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$B/source" -I"$B/source/headers" race/mini-mapped-test.cpp boing-loaded.cpp -pthread -lz -o race/terra-mapped
P="$PWD/race"
cd "$B/vfs"
"$P/terra-mapped" > "$P/unloaded-rerun.csv" 2>"$P/unloaded-rerun.log"; cmp "$P/unloaded-rerun.csv" "$P/unloaded.csv"
TEEF_TERRA_DRIVER75=1 "$P/terra-mapped" > "$P/loaded-rerun.csv" 2>"$P/loaded-rerun.log";cmp "$P/loaded-rerun.csv" "$P/loaded.csv"
TEEF_TERRA_DRIVER75=1 "$P/terra-mapped" split > "$P/loaded-split-rerun.csv" 2>"$P/loaded-split-rerun.log";cmp "$P/loaded-split-rerun.csv" "$P/loaded-split.csv"

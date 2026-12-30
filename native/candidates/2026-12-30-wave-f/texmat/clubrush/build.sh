#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
P=${1:-/tmp/sol-merge-1515}
FLAGS=(-pipe -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${FLAGS[@]}" -I"$P/merged" -I"$P/base" probe.cpp -lz -o original/probe
g++ "${FLAGS[@]}" -DSOL_CLUBRUSH_PROBE -DCANDIDATE -Icandidate -I"$P/merged" -I"$P/base" probe.cpp -lz -o candidate/probe
g++ "${FLAGS[@]}" -O1 -fsanitize=undefined -fno-sanitize-recover=all -DSOL_CLUBRUSH_PROBE -DCANDIDATE -Icandidate -I"$P/merged" -I"$P/base" probe.cpp -lz -o candidate/ubsan

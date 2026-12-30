#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
P=/tmp/car1000-wave07-agent
incs=(-I"$P/dep/paint/src" -I"$P/dep/scene/source" -I"$P/dep/scene/source/adapters" -I"$P/dep/scene/source/headers")
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${flags[@]}" -DCANDIDATE -I. "${incs[@]}" probe.cpp -lz -o candidate
g++ "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all -DCANDIDATE -I. "${incs[@]}" probe.cpp -lz -o sanitizer

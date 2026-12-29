#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p run proof
ln -sfn ../source-assets run/assets
FLAGS=(-pipe -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
build(){ local name=$1; local src=$2; shift 2; g++ "${FLAGS[@]}" "$@" "tests/$src" -lz -o "tests/$name"; }
build furniture-original furniture-test.cpp -Ibase -Imerged -DBASELINE
build furniture-merged furniture-test.cpp -Imerged -Ibase
build human-original human-test.cpp -Ibase -Imerged
build human-merged human-test.cpp -DCANDIDATE -Imerged -Ibase
build wall-original wall-probe.cpp -Ibase -Imerged
build wall-merged wall-probe.cpp -DSOL_CANDIDATE -DSOL_WALL_PROBE -Imerged -Ibase
build mixed-original mixed.cpp -Ibase -Imerged
build mixed-merged mixed.cpp -DMERGED -Imerged -Ibase
build mixed-ubsan mixed.cpp -O1 -fsanitize=undefined -fno-sanitize-recover=all -DMERGED -Imerged -Ibase
build role-compat role-compat.cpp -O1 -fsanitize=undefined -fno-sanitize-recover=all -Imerged -Ibase
tests/role-compat
g++ -std=c++17 -fsyntax-only -Imerged -Ibase tests/scene-syntax.cpp

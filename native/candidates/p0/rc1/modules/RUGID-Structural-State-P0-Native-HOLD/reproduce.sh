#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
R=/tmp/teef-rider-fix/candidate
B=/tmp/elbio-integration/recovery/scene/assets
sha256sum -c dependencies.sha256
[[ -e assets ]] || ln -s "$R/assets" assets
flags=(-std=gnu++17 -O2 -pthread -I "$R" -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${flags[@]}" "$R/play.cpp" "$R/rugid.o" -lz -o teef-base-play
g++ "${flags[@]}" play-structure.cpp "$R/rugid.o" -lz -o teef-structure-play
./teef-structure-play --test-structure > rerun-test.log
./teef-structure-play --audit-structure-banks "$B" > rerun-bank.log
./teef-structure-play --structure-gallery > rerun-gallery.log
./teef-base-play 9000 test > rerun-base.out 2>rerun-base.log
mv telemetry.csv rerun-base.csv
./teef-structure-play 9000 test > rerun-candidate.out 2>rerun-candidate.log
mv telemetry.csv rerun-candidate.csv
cmp rerun-base.csv rerun-candidate.csv
cmp rerun-base.csv base-replay.csv
g++ -std=gnu++17 -O1 -g0 -fsanitize=undefined -fno-sanitize-recover=undefined -I "$R" focused.cpp "$R/rugid.o" -Wl,--gc-sections -ffunction-sections -fdata-sections -lz -o focused-ubsan
./focused-ubsan --test-structure > rerun-ubsan.log
cmp rerun-test.log native-final-test.log
cmp rerun-ubsan.log native-final-test.log

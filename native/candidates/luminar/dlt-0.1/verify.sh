#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
sha256sum -c SHA256SUMS
CXX=${CXX:-g++}
mkdir -p verify/{legacy,native,repeat}
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$PWD/headers")
"$CXX" -std=c++17 -O2 candidate/test.cpp -o verify/unit
"$CXX" -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all candidate/test.cpp -o verify/unit-ubsan
verify/unit > verify/unit.log;verify/unit-ubsan > verify/unit-ubsan.log;cmp verify/unit.log verify/unit-ubsan.log
"$CXX" "${flags[@]}" -DLEGACY original/native.cpp -lz -o verify/old
"$CXX" "${flags[@]}" candidate/native.cpp -lz -o verify/new
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/scene/native-bank.bin"
(cd verify/legacy; ../old ../../scene)
(cd verify/native; ../new ../../scene)
(cd verify/repeat; ../new ../../scene)
for p in verify/legacy/*.ppm; do cmp "$p" "verify/native/$(basename "$p")"; done
for p in verify/native/*.ppm; do cmp "$p" "verify/repeat/$(basename "$p")"; done
(cd verify/native; sha256sum -c ../../proof/native-720p.sha256)
if [[ "${UHD:-0}" == 1 ]]; then mkdir -p verify/uhd; (cd verify/uhd; ../new ../../scene 4k;sha256sum -c ../../proof/native-4k.sha256);fi

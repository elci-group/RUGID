#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
sha256sum -c SHA256SUMS
CXX=${CXX:-g++}
mkdir -p verify/{current,repeat,ubsan,previous}
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$PWD/headers")
"$CXX" -std=c++17 -O2 candidate/direction-test.cpp -o verify/unit
"$CXX" -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all candidate/direction-test.cpp -o verify/unit-ubsan
verify/unit >verify/unit.log;verify/unit-ubsan >verify/unit-ubsan.log;cmp verify/unit.log verify/unit-ubsan.log
"$CXX" "${flags[@]}" candidate/direction-fixture.cpp -lz -o verify/native
"$CXX" "${flags[@]}" -O1 -fsanitize=undefined -fno-sanitize-recover=all candidate/direction-fixture.cpp -lz -o verify/native-ubsan
"$CXX" "${flags[@]}" candidate/native.cpp -lz -o verify/previous-native
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/scene/native-bank.bin"
for name in current repeat; do (cd verify/"$name";../native >log;sha256sum -c ../../proof/unpacked-720p.sha256); done
(cd verify/ubsan;../native-ubsan >log;sha256sum -c ../../proof/unpacked-720p.sha256)
(cd verify/previous;../previous-native ../../scene >log;sha256sum -c ../../proof/previous-native-720p.sha256)
if [[ "${UHD:-0}" == 1 ]];then mkdir -p verify/uhd;(cd verify/uhd;../native 4k >log;sha256sum -c ../../proof/unpacked-4k.sha256);fi

#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
base="$PWD"
sha256sum -c SHA256SUMS
work=$(mktemp -d "${TMPDIR:-/dev/shm}/rugid-dlt04.XXXXXX")
trap 'rm -rf "$work"' EXIT
mkdir -p "$work"/{prior03,prior02,candidate,render}
unzip -oq prior-dlt03.zip -d "$work/prior03"
(cd "$work/prior03";sha256sum -c SHA256SUMS >/dev/null)
unzip -oq "$work/prior03/prior-dlt02.zip" -d "$work/prior02"
(cd "$work/prior02";sha256sum -c SHA256SUMS >/dev/null)
cp candidate/* "$work/candidate/"
cp "$work/prior03/candidate/unified-room.hpp" "$work/candidate/"
for f in texmat-dlt.hpp luminar-direction.hpp texmat.hpp brixton-pic.hpp; do cp "$work/prior02/candidate/$f" "$work/candidate/";done
cd "$work"
CXX=${CXX:-g++}
"$CXX" -std=c++17 -O2 candidate/view-test.cpp -o unit
./unit >unit.log
cmp unit.log "$base/proof/unit.log"
"$CXX" -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all candidate/view-test.cpp -o unit-san
./unit-san >unit-san.log
cmp unit.log unit-san.log
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$work/prior02/headers")
"$CXX" "${flags[@]}" candidate/view-fixture.cpp -lz -o native
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$work/prior02/scene/native-bank.bin"
(cd render;../native >log;sha256sum -c "$base/proof/native.sha256"; cmp oldA.ppm disabledA.ppm; echo '98a61dc80fd98101278f15d4055ce76ca2e48cc008a82a81847d4eac5c33fd6b  oldA.ppm' | sha256sum -c -)
if [[ "${UBSAN_NATIVE:-0}" == 1 ]];then
 "$CXX" "${flags[@]}" -O1 -fsanitize=undefined -fno-sanitize-recover=all candidate/view-fixture.cpp -lz -o native-san
 (cd render;../native-san >san.log;sha256sum -c "$base/proof/native.sha256")
fi

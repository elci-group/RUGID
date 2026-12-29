#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
sha256sum -c SHA256SUMS
test "$(sha256sum prior-dlt02.zip|cut -d' ' -f1)" = 22af1cbf9e04302140f91bc927ff87902066e7cc7d4e5f4388d6f6e676b75a58
mkdir -p prior
unzip -oq prior-dlt02.zip -d prior
(cd prior;sha256sum -c SHA256SUMS >/dev/null)
for dir in headers scene;do [ -e "$dir" ]||ln -s "prior/$dir" "$dir";done
for f in texmat-dlt.hpp render-piccadilly.hpp brixton-pic.hpp texmat.hpp luminar-direction.hpp;do [ -e "candidate/$f" ]||ln -s "../prior/candidate/$f" "candidate/$f";done
CXX=${CXX:-g++}
mkdir -p verify/render
"$CXX" -std=c++17 -O2 candidate/unified-test.cpp -o verify/test
"$CXX" -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all candidate/unified-test.cpp -o verify/test-ubsan
verify/test >verify/unit.log
verify/test-ubsan >verify/unit-ubsan.log
cmp verify/unit.log proof/unit.log
cmp verify/unit.log verify/unit-ubsan.log
"$CXX" -std=c++17 -O2 candidate/quality-test.cpp -o verify/quality
verify/quality >verify/quality.log
# Host times vary, numerical metrics must repeat.
sed -E 's/ ms [0-9.e+-]+/ ms TIME/' verify/quality.log >verify/quality-stable.log
sed -E 's/ ms [0-9.e+-]+/ ms TIME/' proof/quality.log >verify/expected-quality.log
cmp verify/quality-stable.log verify/expected-quality.log
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$PWD/headers")
"$CXX" "${flags[@]}" candidate/unified-fixture.cpp -lz -o verify/native
"$CXX" "${flags[@]}" -O1 -fsanitize=undefined -fno-sanitize-recover=all candidate/unified-fixture.cpp -lz -o verify/native-ubsan
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/scene/native-bank.bin"
(cd verify/render;../native >log;sha256sum -c ../../proof/native-720p.sha256;../native >repeat.log;sha256sum -c ../../proof/native-720p.sha256;../native-ubsan >ubsan.log;sha256sum -c ../../proof/native-720p.sha256)
if [[ "${UHD:-0}" == 1 ]];then (cd verify/render;../native high4k >4k.log;sha256sum -c ../../proof/high-4k.sha256);fi
# Independently compile untouched original 0.2 native fixture, original samples, and check exact previous proof.
"$CXX" "${flags[@]}" prior/candidate/direction-fixture.cpp -lz -o verify/old-native
(cd verify/render;../old-native >old.log;sha256sum -c ../../prior/proof/unpacked-720p.sha256)

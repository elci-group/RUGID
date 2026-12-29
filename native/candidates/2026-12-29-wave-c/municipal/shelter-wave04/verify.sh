#!/bin/bash
set -euo pipefail
blend=$(realpath "$1");register=$(realpath "$2");bank=$(realpath "$3")
cd "$(dirname "$0")"
printf '%s  %s\n' bdfdcee22ec05e9c8f17ae0b6aeebcc5686ad9a8bbff21161766792d7916ffbb "$blend" fd5ad29e95f4c56fab9e1ec72ab6bc4d7d45615a23a6a797081fdf99e5f5f0d0 "$register" 78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1 "$bank" | sha256sum -c -
(cd historical && sha256sum -c ../historical-headers.sha256)
mkdir -p local-proof/{geometry,generated,opt,san}
blender -b "$blend" -t 2 --python export.py -- local-proof/geometry >local-proof/export.log 2>&1
cmp shelters.bin local-proof/geometry/shelters.bin
cmp geometry.json local-proof/geometry/geometry.json
python bridge.py "$register" local-proof/generated >local-proof/bridge.log
cmp generated-manifest.json local-proof/generated/manifest.json
FLAGS=(-std=c++17 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I. -Ihistorical)
for mode in opt san;do
 case "$mode" in opt) opt=(-O2);;san) opt=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);;esac
 g++ "${FLAGS[@]}" "${opt[@]}" native.cpp -lcrypto -lz -o local-proof/native-"$mode"
 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$bank" local-proof/native-"$mode" shelters.bin local-proof/generated local-proof/"$mode" >local-proof/native-"$mode".log
 cmp native.log local-proof/native-"$mode".log
done
(cd local-proof/opt && sha256sum -c ../../native-pixels.sha256)
for p in local-proof/opt/*;do cmp "$p" "local-proof/san/$(basename "$p")";done
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/local-proof/not-a-bank" local-proof/native-opt shelters.bin local-proof/generated local-proof/opt no-bank >local-proof/missing.log
printf 'corrupt' >local-proof/invalid.bank
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/local-proof/invalid.bank" local-proof/native-opt shelters.bin local-proof/generated local-proof/opt no-bank >local-proof/corrupt.log
# Bank diagnostic banner may vary, but native geometry/optical result lines are exact.
grep -E '^(group_|variant=)' local-proof/missing.log >local-proof/missing-results.log
grep -E '^(group_|variant=)' local-proof/corrupt.log >local-proof/corrupt-results.log
cmp native-missing-results.log local-proof/missing-results.log
cmp native-missing-results.log local-proof/corrupt-results.log
g++ "${FLAGS[@]}" -O2 wave03-probe.cpp -lcrypto -lz -o local-proof/wave03-probe
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$bank" local-proof/wave03-probe local-proof/generated/490003314R-wide-04a.rgba local-proof/generated/490012462N-wide-04a.rgba local-proof/wave03.ppm >local-proof/wave03.log
printf '%s  %s\n' 3021433977a9463240ab62cea92c599a75efe4694a4396e5d429aa64317360cf local-proof/wave03.ppm |sha256sum -c -
g++ -std=c++17 -O2 native-glass.cpp -o local-proof/glass-proof
local-proof/glass-proof >local-proof/glass.log
cmp glass-proof.log local-proof/glass.log
echo 'Verified exact source regeneration, native RGB/depth, opt-out, missing/corrupt controls, original panel and analytic glass regression'

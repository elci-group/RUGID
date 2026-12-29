#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
scene=$(realpath "$1"); mini=$(realpath "$2"); bank=$(realpath "$3")
printf '%s  %s\n' 14e1035dbaddd737b6b271d79e20fae4404a966eaf4fe0d37f42a69cf3841875 "$scene" 0a9dd9b604ad51e4c40f16630a1222c6fcd2b3202612df3372df9eb728d1f60c "$mini" 78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1 "$bank" | sha256sum -c -
(cd historical && sha256sum -c ../historical-headers.sha256)
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$bank"
mkdir -p local-proof
for mode in opt san; do
 case "$mode" in opt) flags=(-O2);; san) flags=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);; esac
 g++ -std=c++17 "${flags[@]}" actor-test.cpp -lcrypto -lz -o local-proof/actor-test-$mode
 local-proof/actor-test-$mode "$scene" "$mini" >local-proof/actor-test-$mode.log
 cmp actor-test.log local-proof/actor-test-$mode.log
 g++ -std=c++17 "${flags[@]}" -pthread -I. -Ihistorical/headers -Ihistorical native-actor.cpp -lcrypto -lz -o local-proof/native-actor-$mode
 local-proof/native-actor-$mode "$scene" "$mini" emit >local-proof/native-$mode.out 2>local-proof/native-$mode.log
 cmp native-final.log local-proof/native-$mode.log
done
cmp local-proof/native-opt.out local-proof/native-san.out
python3 report-actor.py local-proof/native-opt.out > local-proof/proof.json
cmp proof.json local-proof/proof.json
g++ -std=c++17 -O2 -Iv03 v03/index-test.cpp -lcrypto -lz -o local-proof/index
local-proof/index "$scene" >local-proof/index.log
cmp v03/index.log local-proof/index.log
g++ -std=c++17 -O2 -pthread -Iv03 -Ihistorical/headers -Ihistorical v03/native.cpp -lcrypto -lz -o local-proof/static
python3 v03/report.py ./local-proof/static --paths "$scene" "$bank" >local-proof/static.json 2>local-proof/static.log
cmp v03/raw-final.json local-proof/static.json
cmp v03/native-final.log local-proof/static.log
printf '%s\n' 'all source pins, previous regression, O2/UBSan and raw paired proof verified'

#!/usr/bin/env bash
set -euo pipefail
test "$#" = 3
SOURCE="$(cd "$(dirname "$0")" && pwd)"
PRIOR="$(realpath "$1")"; RALLY="$(realpath "$2")"; OVERLAY="$(realpath "$3")"
check(){ test "$(sha256sum "$1" | cut -d' ' -f1)" = "$2"; }
check "$PRIOR" 4ab784c536be6244727c8b75b725442f56e133ca168e96591f419f23f8b5cdb3
check "$RALLY" 0b4310c2d1cbb3147f10180737d8da75e49018fceec12fc1b1a41f95d690c366
check "$OVERLAY" 9656434b836eb52748f42091af64c245097a71dd19cce773b57eb65b347990e0
(cd "$SOURCE" && sha256sum -c SHA256SUMS)
ROOT="$(mktemp -d "${TMPDIR:-/tmp}/tx-rex-replay.XXXXXX")"
cd "$ROOT"
mkdir baseline proof headers
unzip -qo "$PRIOR" -d baseline
(cd baseline && sha256sum -c SHA256SUMS)
cp -r "$SOURCE/candidate" .
cp "$SOURCE/run-native.py" "$SOURCE/verify-proof.py" .
unzip -p "$OVERLAY" overlay/source/render.hpp >baseline/render.hpp
unzip -p "$OVERLAY" overlay/source/route-surfaces.hpp >baseline/route-surfaces.hpp
cmp baseline/render.hpp candidate/render.hpp
cmp baseline/route-surfaces.hpp candidate/route-surfaces.hpp
# Use the exact historical header tree actually compiled in the qualified native pass.
cp -r "$SOURCE/headers/." headers/

flags=(-std=c++17 -O2 -ffunction-sections -fdata-sections -Wl,--gc-sections)
for variant in baseline candidate; do
 g++ "${flags[@]}" -I"$variant" -Iheaders "$variant/race/tx-test.cpp" "$variant/boing-loaded.cpp" -pthread -lz -o "$variant-tx"
 g++ "${flags[@]}" -I"$variant" -Iheaders "$variant/race/mini-regression.cpp" "$variant/boing-loaded.cpp" -pthread -lz -o "$variant-mini"
done
g++ "${flags[@]}" -Icandidate -Iheaders candidate/race/tx-rex-test.cpp candidate/boing-loaded.cpp -pthread -lz -o rex-test
g++ "${flags[@]}" -fsanitize=undefined -fno-sanitize-recover=all -Icandidate -Iheaders candidate/race/tx-rex-test.cpp candidate/boing-loaded.cpp -pthread -lz -o rex-ubsan
python run-native.py "$RALLY" bash -c '
set -e
D="$1"; EXPECT="$2"
for m in mapped hysteresis empty no-fuel full fault pure-ev deplete; do
 "$D/rex-test" "$m" >"$D/proof/rex-$m.csv" 2>"$D/proof/rex-$m.log"
 cmp "$D/proof/rex-$m.csv" "$EXPECT/proof/rex-$m.csv"
 cmp "$D/proof/rex-$m.log" "$EXPECT/proof/rex-$m.log"
 for bin in rex-test rex-ubsan; do
  "$D/$bin" "$m" >"$D/proof/repeat.csv" 2>"$D/proof/repeat.log"
  cmp "$D/proof/repeat.csv" "$D/proof/rex-$m.csv"
  cmp "$D/proof/repeat.log" "$D/proof/rex-$m.log"
 done
 echo "Native + O2 repeat + UBSan exact: $m"
done
for m in mapped split full empty; do
 "$D/baseline-tx" "$m" >"$D/proof/prior.csv" 2>"$D/proof/prior.log"
 "$D/candidate-tx" "$m" >"$D/proof/ev-$m.csv" 2>"$D/proof/ev-$m.log"
 cmp "$D/proof/prior.csv" "$D/baseline/$m-new.csv"
 cmp "$D/proof/prior.log" "$D/baseline/$m-final.log"
 cmp "$D/proof/ev-$m.csv" "$D/baseline/$m-new.csv"
 cmp "$D/proof/ev-$m.log" "$D/baseline/$m-final.log"
done
for m in unloaded loaded split; do
 if [ "$m" = "unloaded" ]; then unset TEEF_TERRA_DRIVER75; mode=mapped; elif [ "$m" = "loaded" ]; then export TEEF_TERRA_DRIVER75=1; mode=mapped; else export TEEF_TERRA_DRIVER75=1; mode=split; fi
 "$D/baseline-mini" "$mode" >"$D/proof/mini-before-$m.csv" 2>"$D/proof/mini-before-$m.log"
 "$D/candidate-mini" "$mode" >"$D/proof/mini-after-$m.csv" 2>"$D/proof/mini-after-$m.log"
 cmp "$D/proof/mini-before-$m.csv" "$D/proof/mini-after-$m.csv"
 cmp "$D/proof/mini-before-$m.log" "$D/proof/mini-after-$m.log"
 cmp "$D/proof/mini-after-$m.log" "$D/baseline/legacy-$m.log"
done
' _ "$ROOT" "$SOURCE"
python verify-proof.py
cmp proof/independent.json "$SOURCE/proof/independent.json"
echo "Native replay complete and exact. Saved at $ROOT"

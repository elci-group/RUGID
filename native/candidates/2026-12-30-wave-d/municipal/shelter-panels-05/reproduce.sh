#!/bin/bash
set -euo pipefail
if [ "$#" -ne 5 ]; then echo 'usage: reproduce.sh WAVE01_UNPACKED WAVE04_UNPACKED LONDON_REGISTER_ZIP EXACT_BANK_BIN FRESH_WORKDIR' >&2; exit 2; fi
ROOT="$(cd "$(dirname "$0")" && pwd)"
W01="$(realpath "$1")"; W04="$(realpath "$2")"; REG="$(realpath "$3")"; BANK="$(realpath "$4")"; OUT="$(realpath -m "$5")"
test ! -e "$OUT"; mkdir -p "$OUT"; cd "$ROOT"
sha256sum -c SHA256SUMS
export TEEF_MUNICIPAL_REGISTER="$REG"
(cd "$W04" && python bridge.py "$REG" "$OUT/legacy") > "$OUT/legacy.log"
cmp "$OUT/legacy/manifest.json" "$W04/generated-manifest.json"
python display.py "$W01" "$W04" --out "$OUT/dated" >"$OUT/generator.log"
for f in manifest.json manifest.tsv queries.json report.json;do cmp "$OUT/dated/$f" "generated/$f";done
python verify_art.py "$OUT/dated" >"$OUT/art-replay.log";cmp "$OUT/art-replay.log" art-replay.log
python walk_test.py "$W01" "$W04" "$OUT/walk.json" >"$OUT/walk.log";cmp "$OUT/walk.json" walk-proof.json
./native-run.sh "$W04" "$BANK" "$OUT/render" "$OUT/dated" "$OUT/legacy" >"$OUT/render.log" 2>"$OUT/build.log"
cmp "$OUT/render/native-opt.log" proof/native-opt.log
cmp "$OUT/render/screen-sha256.txt" proof/screen-sha256.txt
echo "Verified exact query, payload, proximity, optimized/UBSan native and PPM replays."

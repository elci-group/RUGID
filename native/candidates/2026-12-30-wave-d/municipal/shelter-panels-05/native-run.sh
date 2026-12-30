#!/bin/bash
set -euo pipefail
ROOT="$(cd "$(dirname "$0")" && pwd)"
W04="$(realpath "$1")"; BANK="$(realpath "$2")"; OUT="${3:-$ROOT/proof}"; NEW="${4:-$ROOT/generated}"; OLD="${5:-$W04/generated}"
test "$(sha256sum "$BANK"|cut -d' ' -f1)" = '78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1'
(cd "$W04/historical" && sha256sum -c ../historical-headers.sha256 >/dev/null)
python - "$ROOT/source-pins.json" "$W04" <<'PYVALIDATE'
from pathlib import Path
import hashlib,json,sys
p=Path(sys.argv[2])
for f,h in json.loads(Path(sys.argv[1]).read_text())['native_Wave04'].items():
    with (p/f).open('rb') as inp:assert hashlib.file_digest(inp,'sha256').hexdigest()==h,f
PYVALIDATE
FLAGS=(-std=c++17 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$W04" -I"$W04/historical")
cd "$ROOT"
mkdir -p "$OUT"
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$BANK"
for mode in opt san;do
 case "$mode" in opt) opt=(-O2);proof=(proof);;san) opt=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);proof=();;esac
 g++ "${FLAGS[@]}" "${opt[@]}" native05.cpp -lcrypto -lz -o "$OUT/native-$mode"
 "$OUT/native-$mode" "$W04/shelters.bin" "$OLD" "$NEW" "$W04/native-pixels.sha256" "$OUT" "${proof[@]}" >"$OUT/native-$mode.log"
done
cmp "$OUT/native-opt.log" "$OUT/native-san.log"
(cd "$OUT"&&sha256sum *.ppm)> "$OUT/screen-sha256.txt"
cat "$OUT/native-opt.log"

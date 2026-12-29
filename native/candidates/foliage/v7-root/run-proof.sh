#!/bin/bash
set -euo pipefail
P=$(cd "$(dirname "$0")"&&pwd)
old=/tmp/foliage-root-optics-0629
V7=/tmp/rugid-foliage-submm-0627
H=/tmp/teef-restore-0300/handoff/src
S=/tmp/park-extra-dalston-0603/DCE-native.tri
B=/tmp/dce-v6e-pilot-0620/combined-bank.bin
M=/tmp/rugid-foliage-0257
R=$(mktemp -d /dev/shm/dce-v7-root.XXXXXX)
trap 'rm -rf "$R"' EXIT
cd "$R"
python "$P/cook-basal.py" "$R" "$P"
B="$R/combined-basal.bin"
export ROOT_BARK_RGB="$R/basal.rgb"
g++ -std=gnu++17 -O2 -pthread -I "$H" -I "$P" "$P/pilot.cpp" -lz -lcrypto -o pilot >"$P/compile.log" 2>&1
g++ -std=gnu++17 -O2 -pthread -I "$H" -I "$P" "$P/audit.cpp" -lz -lcrypto -o audit >"$P/audit-compile.log" 2>&1
./audit "$S" >"$P/audit.log" 2>&1
# Copy the metadata source into RAM so quote-header lookup follows chosen include path, not P.
cp "$P/meta-audit.cpp" meta.cpp
g++ -std=c++17 -O2 -I "$old" meta.cpp -lcrypto -o meta-old
g++ -std=c++17 -O2 -DV7 -I "$P" meta.cpp -lcrypto -o meta-new
./meta-old >"$P/meta-v6e.log"
./meta-new >"$P/meta-v7.log"
awk '/^meta/{print $2,$4,$6}' "$P/meta-v6e.log" > old.meta
awk '/^meta/{print $2,$4,$6}' "$P/meta-v7.log" > new.meta
cmp old.meta new.meta
sha256sum pilot audit meta-old meta-new >"$P/executable-pins.sha256"
for view in 0 2 3;do
 for mode in 0 1;do
  D="$P/view${view}-${mode}";mkdir -p "$D"
  TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$B" python "$P/measure.py" "$D/native.log" "$R/pilot" "$S" "$M/bark/phase3" "$M/leaf-v5/materials-v51" "$view" "$mode"
  python - "$D" <<'PY'
from pathlib import Path
from PIL import Image
import hashlib,sys
D=Path(sys.argv[1]);ps=list(Path('.').glob('*.ppm'));D.joinpath('raw.sha256').write_text(''.join(hashlib.sha256(p.read_bytes()).hexdigest()+'  '+p.name+'\n' for p in sorted(ps)))
for p in ps:
 im=Image.open(p);im.thumbnail((960,540));im.save(D/p.with_suffix('.jpg').name,quality=86);p.unlink()
PY
 done
done
# Exact repetition of candidate 0 independent process (same native raw PPM pixels)
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$B" python "$P/measure.py" "$P/repeat.log" "$R/pilot" "$S" "$M/bark/phase3" "$M/leaf-v5/materials-v51" 0 1
sha256sum *ppm > "$P/repeat-raw.sha256"
cmp "$P/repeat-raw.sha256" "$P/view0-1/raw.sha256"

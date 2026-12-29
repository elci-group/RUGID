#!/usr/bin/env bash
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"
: "${MERGE:?}" "${WAVE02_WALL:?}" "${EBUILD:?}" "${ETERRAIN:?}"
readlink -f "$D"
W=${W:-$(mktemp -d)}
mkdir -p "$W"; cd "$W"; [ -e assets ] || ln -s "$MERGE/source-assets" assets
export TEEF_TEXMAT=1
export TEEF_TEXMAT_BANK="$MERGE/source-assets/native-bank.bin"
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -DSOL_WALL_PROBE)
includes=(-I"$MERGE/merged" -I"$MERGE/base")
g++ "${flags[@]}" -DPLOUGH_CANDIDATE -I"$D/src" "${includes[@]}" "$D/probe.cpp" -lz -o candidate
g++ "${flags[@]}" -I"$WAVE02_WALL" "${includes[@]}" "$D/probe.cpp" -lz -o wave02
g++ "${flags[@]}" -O1 -fsanitize=undefined -fno-sanitize-recover=undefined -DPLOUGH_CANDIDATE -I"$D/src" "${includes[@]}" "$D/probe.cpp" -lz -o sanitizer
python3 - "$EBUILD" "$TEEF_TEXMAT_BANK" <<'PY'
from pathlib import Path
import sys,zlib,struct
x=Path(sys.argv[1]).read_bytes();p=bytearray(zlib.decompress(x[16:]))
p[37264+4]^=1;Path('mutant-buildings.tlb').write_bytes(x[:16]+zlib.compress(p,9))
p=bytearray(Path(sys.argv[2]).read_bytes());p[40+3*16384+7]^=1
Path('corrupt-bank.bin').write_bytes(p)
struct.pack_into('<I',p,16,zlib.crc32(p[40:]));Path('valid-wrong-brick-bank.bin').write_bytes(p)
PY
for pose in near far church; do
  ./candidate "$EBUILD" "$ETERRAIN" "$pose" pair yes > "$pose-pair.raw" 2> "$pose.log"
  ./wave02 "$EBUILD" "$ETERRAIN" "$pose" baseline yes > "$pose-wave02.raw"
  ./candidate "$EBUILD" "$ETERRAIN" "$pose" baseline yes > "$pose-disabled.raw"
  cmp "$pose-wave02.raw" "$pose-disabled.raw"
  ./sanitizer "$EBUILD" "$ETERRAIN" "$pose" pair yes > "$pose-ubsan.raw" 2> "$pose-ubsan.log"
  cmp "$pose-pair.raw" "$pose-ubsan.raw"
done
./candidate "$W/mutant-buildings.tlb" "$ETERRAIN" near checks yes > /dev/null 2> mutation.log
for bank in missing-bank.bin corrupt-bank.bin valid-wrong-brick-bank.bin; do
 TEEF_TEXMAT_BANK="$W/$bank" ./candidate "$EBUILD" "$ETERRAIN" near checks no > /dev/null 2> "$bank.log"
done
cat near.log far.log church.log mutation.log missing-bank.bin.log corrupt-bank.bin.log valid-wrong-brick-bank.bin.log
sha256sum *-pair.raw *-wave02.raw *-disabled.raw *-ubsan.raw

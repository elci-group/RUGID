#!/bin/bash
set -euo pipefail
root=$(cd "$(dirname "$0")" && pwd);cd "$root";sha256sum -c SHA256SUMS
prior=$(realpath "${1:-$root/RUGID-Luminar-DLT-0.9-Direct-Sky-HOLD.zip}")
echo "760a99d1707847a4e1247cc489db746d5a11b36fe7a0b4282c14307b37167aac  $prior" | sha256sum -c -
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
mkdir "$tmp/prior09" "$tmp/prior08"
unzip -q "$prior" -d "$tmp/prior09"
(cd "$tmp/prior09";sha256sum -c SHA256SUMS >/dev/null)
unzip -q "$tmp/prior09/RUGID-Luminar-DLT-0.8-Sparse-Incident-HOLD.zip" -d "$tmp/prior08"
(cd "$tmp/prior08";sha256sum -c SHA256SUMS >/dev/null)
cd "$tmp/prior08"
cp "$tmp/prior09"/{luminar-view.hpp,sky-incident.hpp} .
cp "$root"/{luminar-world-optics.hpp,shoulder-room.hpp,shoulder-test.cpp,native-shoulder.cpp} .
for mode in O2 UBSAN; do
 flags=(-pipe -std=c++17 -O2)
 if [[ "$mode" = UBSAN ]];then flags+=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);fi
 g++ "${flags[@]}" shoulder-test.cpp -o test
 ./test >test.log;cmp "$root/shoulder-test.log" test.log
 g++ "${flags[@]}" -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Iheaders native-shoulder.cpp -lz -o native
 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/scene/native-bank.bin" ./native >native.log
 cmp "$root/native.log" native.log
 python - "$root" <<'PY'
import gzip,hashlib,json,pathlib,sys
p=pathlib.Path('.');r={f.name:hashlib.sha256(gzip.decompress(f.read_bytes())).hexdigest() for f in sorted(p.glob('*.ppm.gz'))}
assert r==json.load(open(pathlib.Path(sys.argv[1])/'raw.sha256.json'))
PY
 echo "$mode native and unit proofs identical"
 rm -f native test *.ppm.gz
done
echo VERIFIED

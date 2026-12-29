#!/bin/bash
set -euo pipefail
root=$(cd "$(dirname "$0")" && pwd)
cd "$root";sha256sum -c SHA256SUMS
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
gzip -cd stage-native.tri.gz >"$tmp/stage-native.tri"
echo "0f00a6eb56931402be472c79e5ef01191dfe8c3def98bcf8b0988a2176a976ae  $tmp/stage-native.tri" | sha256sum -c -
cd "$tmp"
for mode in O2 UBSAN;do
 flags=(-pipe -std=c++17 -O2)
 if [[ "$mode" = UBSAN ]];then flags+=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);fi
 g++ "${flags[@]}" -I"$root/headers" "$root/stage-probe.cpp" -lpthread -lz -o probe
 for v in 0 1;do TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$root/stage-texmat.bin" ./probe "$tmp/stage-native.tri" "$v" >"run-$v.log" 2>&1
   diff -u <(grep -v '^perf ' "$root/final-$v.log") <(grep -v '^perf ' "run-$v.log")
 done
 python - "$root" <<'PY'
import gzip,hashlib,json,pathlib,sys
p=pathlib.Path('.');r={f.name:hashlib.sha256(gzip.decompress(f.read_bytes())).hexdigest() for f in sorted(p.glob('view*.ppm.gz'))};assert r==json.load(open(pathlib.Path(sys.argv[1])/'raw-hashes.json'));print('16 raw RGB hashes exact')
PY
 rm -f probe view*.ppm.gz
done
echo VERIFIED

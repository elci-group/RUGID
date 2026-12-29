#!/bin/bash
# Verify release from exact DLT 0.8 artifact without needing any local project checkout.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd);prior=$(realpath "${1:-$here/RUGID-Luminar-DLT-0.8-Sparse-Incident-HOLD.zip}")
cd "$here";sha256sum -c SHA256SUMS
echo "ed0b3616a6682d7735b6d559f93c098ee2383303d2314478d62068d86a7d5b91  $prior" | sha256sum -c -
tmp=$(mktemp -d);trap 'rm -rf "$tmp"' EXIT
unzip -q "$prior" -d "$tmp";cd "$tmp";sha256sum -c SHA256SUMS >/dev/null
cp "$here"/{luminar-view.hpp,sky-incident.hpp,sky-test.cpp,sky-reference.cpp,native-sky-test.cpp} .
for mode in O2 UBSAN;do
 flags=(-pipe -std=c++17 -O2)
 if [[ "$mode" = UBSAN ]];then flags+=(-O1 -fsanitize=undefined -fno-sanitize-recover=all);fi
 for t in sided-test cone-test aperture-test legacy-view-test sparse-test sky-test sky-reference;do
  g++ "${flags[@]}" "$t.cpp" -o unit
  ./unit >unit.log
  if [[ "$t" = sky-* ]];then cmp "$here/$t.log" unit.log;else cmp "$t.log" unit.log;fi
  echo "$mode $t exact"
 done
 rm unit
 g++ "${flags[@]}" -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Iheaders native-sky-test.cpp -lz -o native
 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$tmp/scene/native-bank.bin" ./native >native.log
 cmp "$here/native-sky.log" native.log
 for f in legacy-*.ppm.gz sky-*.ppm.gz;do printf '%s  %s\n' "$(gzip -cd "$f"|sha256sum|cut -d' ' -f1)" "$f";done >sky-raw.sha256
 cmp "$here/raw.sha256" sky-raw.sha256
 rm native legacy-*.ppm.gz sky-*.ppm.gz
done
echo VERIFIED

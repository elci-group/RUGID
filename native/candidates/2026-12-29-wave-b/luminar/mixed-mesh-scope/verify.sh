#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
dlt=$(realpath "$1"); headers=$(realpath "$2"); scene=$(realpath "$3"); bank=$(realpath "$4"); mini=$(realpath "$5")
printf '%s  %s\n' 9a1f647534706312c8971a1a3f3af9d6ee12c995a67ce5b5ba4e0234d9ab8a52 "$dlt/render-piccadilly.hpp" 14e1035dbaddd737b6b271d79e20fae4404a966eaf4fe0d37f42a69cf3841875 "$scene" 78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1 "$bank" 0a9dd9b604ad51e4c40f16630a1222c6fcd2b3202612df3372df9eb728d1f60c "$mini" | sha256sum -c -
w=$(mktemp -d); trap 'rm -rf "$w"' EXIT
cp "$here/"*.hpp "$here/"*.cpp "$here/report.py" "$w/"
cp "$dlt/render-piccadilly.hpp" "$w/original.hpp"
cp "$dlt/render-piccadilly.hpp" "$w/render-piccadilly.hpp"
(cd "$w" && patch -p1 < "$here/render-mesh-scope.patch")
cmp "$w/render-piccadilly.hpp" "$here/render-piccadilly.hpp"
cd "$w"
for mode in opt san;do
 case "$mode" in opt) flags=-O2;; san) flags="-O1 -fsanitize=undefined -fno-sanitize-recover=all";; esac
 g++ -std=c++17 $flags scope-test.cpp -o scope-test -lz
 ./scope-test "$scene" "$mini" >scope.log 2>&1
 cmp scope.log "$here/scope.log"
 g++ -std=c++17 $flags stream-test.cpp -o stream-test -lz
 ./stream-test "$scene" >stream.log 2>&1
 cmp stream.log "$here/stream.log"
 g++ -std=c++17 $flags -pthread -I"$headers" -I"$dlt" native.cpp -o native -lz
 python report.py ./native "$scene" "$bank" >hash.json 2>native.log
 cmp hash.json "$here/raw.sha256.json"
 cmp native.log "$here/raw.log"
done
g++ -std=c++17 -O2 -pthread -I"$headers" -I"$dlt" legacy.cpp -o legacy-patched -lz
g++ -std=c++17 -O2 -pthread -I"$headers" -I"$dlt" -DRENDER_HEADER='"original.hpp"' legacy.cpp -o legacy-original -lz
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$bank" ./legacy-patched "$scene" | sha256sum >legacy-patched.sha256
TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$bank" ./legacy-original "$scene" | sha256sum >legacy-original.sha256
cmp legacy-patched.sha256 legacy-original.sha256
cmp legacy-original.sha256 "$here/legacy-original.sha256"
cat scope.log stream.log native.log

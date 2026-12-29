#!/bin/sh
set -eu
here=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
header=$(realpath "$1");dlt=$(realpath "$2");scene=$(realpath "$3");bank=$(realpath "$4")
printf '%s  %s\n' 14e1035dbaddd737b6b271d79e20fae4404a966eaf4fe0d37f42a69cf3841875 "$scene" 78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1 "$bank" | sha256sum -c -
cd "$here"
for mode in opt san; do
 case "$mode" in opt) flags=-O2;; san) flags="-O1 -fsanitize=undefined -fno-sanitize-recover=all";; esac
 g++ -std=c++17 $flags -I. index-test.cpp -lcrypto -lz -o local-index-$mode
 ./local-index-$mode "$scene" >local-index-$mode.log
 cmp index.log local-index-$mode.log
 g++ -std=c++17 $flags -pthread -I. -I"$header" -I"$dlt" native.cpp -lcrypto -lz -o local-native-$mode
 python report.py ./local-native-$mode --paths "$scene" "$bank" > local-native-$mode.json 2>local-native-$mode.log
 cmp raw-final.json local-native-$mode.json
 cmp native-final.log local-native-$mode.log
done

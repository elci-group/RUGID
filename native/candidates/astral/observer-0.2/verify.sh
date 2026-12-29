#!/usr/bin/env bash
set -euo pipefail
ROOT=$(cd "$(dirname "$0")" && pwd)
cd "$ROOT"
sha256sum -c SHA256SUMS
W=$(mktemp -d "${TMPDIR:-/tmp}/astral02-verify.XXXXXX")
trap 'rm -rf -- "$W"' EXIT
mkdir -p "$W"/{cat,ep,native,erfa,bridge}
unzip -q dependencies/Astral-Catalogue-Noncommercial-Reference.zip -d "$W/cat"
unzip -q dependencies/Astral-DE441-Native-Observer-V01.zip -d "$W/ep"
unzip -q dependencies/RUGID-Astral-Native-Sky-0.1-HOLD.zip -d "$W/native"
tar xzf dependencies/erfa-v2.0.1.tar.gz -C "$W/erfa"
cp bridge/* "$W/bridge/"
( cd "$W/cat"; sha256sum -c SHA256SUMS; g++ -std=c++17 -O2 native-test.cpp -o native-test; ./native-test | tee "$W/catalogue.log"; cmp "$W/catalogue.log" native-test.log )
( cd "$W/ep"; python3 verify.py > "$W/ephemeris.log"; tail -1 "$W/ephemeris.log" )
export ERFA_SRC="$W/erfa/erfa-2.0.1"
(
 cd "$ERFA_SRC";mkdir -p obj
 find src -maxdepth 1 -name '*.c' ! -name 't_erfa*' ! -name 'erfaversion.c' -print0 | xargs -0 -P4 -I{} sh -c 'gcc -std=c99 -O2 -Isrc -c "$1" -o "obj/$(basename "${1%.c}").o"' _ {}
 ar rcs obj/liberfa.a obj/*.o
 gcc -O2 -Isrc src/t_erfa_c.c obj/liberfa.a -lm -o obj/erfa-selftest
 obj/erfa-selftest
)
export ASTRAL_CATALOGUE="$W/cat/stars.csv"
export ASTRAL_EPHEMERIS="$W/ep/astral-de441-2024-2032.bin"
(
 cd "$W/bridge"
 LIB="$ERFA_SRC/obj/liberfa.a"
 common=(-std=c++17 -O2 -I"$ERFA_SRC/src" -I"$W/native/native" -I"$W/cat" -I"$W/ep")
 g++ "${common[@]}" test.cpp -o env;./env > env.log;cmp env.log "$ROOT/evidence/bridge-test.txt";head -1 env.log
 g++ "${common[@]}" joined-test.cpp -o joined;./joined "$ASTRAL_EPHEMERIS" > joined.log;cmp joined.log "$ROOT/evidence/joined-test.txt";cat joined.log
 g++ "${common[@]}" tide-test.cpp -o tide;./tide "$ASTRAL_EPHEMERIS" > tide.log;cmp tide.log "$ROOT/evidence/tide-test.txt";cat tide.log
 g++ "${common[@]}" erfa-test.cpp "$LIB" -lm -o erfa;./erfa "$ASTRAL_CATALOGUE" > erfa.log;cmp erfa.log "$ROOT/evidence/erfa-test.txt";cat erfa.log
 g++ "${common[@]}" region-test.cpp "$LIB" -lm -o region;./region "$ASTRAL_CATALOGUE" "$W/cat/constellation-boundaries.csv" > region.log;cmp region.log "$ROOT/evidence/region-test.txt";cat region.log
 g++ "${common[@]}" atlas.cpp "$LIB" -lm -o atlas;./atlas "$ASTRAL_CATALOGUE" "$ASTRAL_EPHEMERIS" > atlas.csv 2>atlas-moon.txt
 cmp atlas.csv "$ROOT/evidence/atlas.csv";cmp atlas-moon.txt "$ROOT/evidence/atlas-moon.txt"
)
( cd "$W/native"; UHD="${UHD:-1}" bash verify.sh )
echo 'ASTRAL 0.2 offline source, ephemeris, classifier, ERFA, environment and native Frame verification PASS'

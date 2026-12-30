#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
if [[ $# -ne 4 ]]; then echo "usage: $0 /native/sol-merge /ELBIO-T027-V01.blend /deployed/ClubRush.bin.gz /prior/ELBIO-T027-V01-Common-Club-Rush-HOLD.zip"; exit 2; fi
P="$(realpath "$1")"; master="$(realpath "$2")"; deployed="$(realpath "$3")"; archive="$(realpath "$4")"
(cd "$P" && sha256sum -c "$OLDPWD/native-dependencies.sha256")
blender -b -t 2 --python export.py -- "$master" "$deployed" > export.log 2>&1
blender -b -t 2 --python verify-source.py -- "$master" "$deployed" > independent-source.log 2>&1
python cook_pages.py "$archive"
python patch.py "$P/merged/render.hpp"
./build.sh "$P" > build.log 2>&1
g++ -std=c++17 -O2 -Icandidate -I"$P/base" bank-check.cpp -lz -o bank-check
prior=$(mktemp); trap 'rm -f "$prior"' EXIT
unzip -p "$archive" rush-texmat.bin > "$prior"
TEEF_TEXMAT=0 ./bank-check "$prior" ClubRush.pages source.raw ClubRush.uvrole > bank-check.log
python run-proof.py "$P/source-assets/native-bank.bin"
python review.py

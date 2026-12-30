#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
cd -- "$(dirname -- "$0")"
D="$PWD"
H09_CHARACTER_ROOT="$(printenv H09_CHARACTER_ROOT || echo /tmp/teef-character-rebuild-v02)"
H09_MERGE_ROOT="$(printenv H09_MERGE_ROOT || echo /tmp/sol-merge-1515)"
H09_PIPELINE_ROOT="$(printenv H09_PIPELINE_ROOT || echo /tmp/teef-character-pipeline-v01)"
export H09_CHARACTER_ROOT H09_MERGE_ROOT H09_PIPELINE_ROOT PYTHONDONTWRITEBYTECODE=1
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$H09_MERGE_ROOT/source-assets/native-bank.bin" TEEF_HUMAN_BANK="$H09_MERGE_ROOT/source-assets/humans"
printf '%s  %s\n' \
  'ada36c1126884272e212deee02d7ce7efe38ef7bba5d0d6180baf49bd725000e' "$H09_CHARACTER_ROOT/native/render.hpp" \
  '7055e471cbfcdc2c629c86364cd0852b45c0390e16e5123b166ffe3a8330376b' "$H09_MERGE_ROOT/merged/render.hpp" \
  '2494d81909d217de951a469cc0392480f44c9214652f47a1d50a14983214494b' "$H09_MERGE_ROOT/merged/human-texmat.hpp" \
  '78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1' "$TEEF_TEXMAT_BANK" \
  '9caba1c548af78a7d14f35375f743ab1932381730d927c9b2e03d464ff067a4a' "$H09_CHARACTER_ROOT/reference/franchise.py" \
  '37d46952d8f0309e85722aa40879055b3e35ab96bc4555fa612bb83223d21f5c' "$H09_PIPELINE_ROOT/audit.py" \
  | sha256sum --check -
python3 source_audit.py
printf '%s  %s\n' '2b8fa6abcb9e66e3024bf821a895ff4f0e74c209a3a7c407667c7067a2e51bf9' 'H09-optical-uv-sidecar.bin' | sha256sum --check -
TMPDIR="$D" g++ -pipe -std=c++17 -O2 -I "$H09_CHARACTER_ROOT/native" -I "$H09_MERGE_ROOT/merged" -I "$H09_MERGE_ROOT/base" probe.cpp -lz -o probe
./probe H09-baseline.chruv.gz H09-optical-uv-sidecar.bin native | tee native.log
python3 negative.py | tee negative.log
python3 review.py

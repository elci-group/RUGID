#!/usr/bin/env bash
set -euo pipefail
ulimit -c 0
cd -- "$(dirname -- "$0")"
export H06_CHARACTER_ROOT="${H06_CHARACTER_ROOT:-/tmp/teef-character-rebuild-v02}" H06_MERGE_ROOT="${H06_MERGE_ROOT:-/tmp/sol-merge-1515}" H06_PIPELINE_ROOT="${H06_PIPELINE_ROOT:-/tmp/teef-character-pipeline-v01}"
printf '%s  %s\n' \
 'ada36c1126884272e212deee02d7ce7efe38ef7bba5d0d6180baf49bd725000e' "$H06_CHARACTER_ROOT/native/render.hpp" \
 '7055e471cbfcdc2c629c86364cd0852b45c0390e16e5123b166ffe3a8330376b' "$H06_MERGE_ROOT/merged/render.hpp" \
 '2494d81909d217de951a469cc0392480f44c9214652f47a1d50a14983214494b' "$H06_MERGE_ROOT/merged/human-texmat.hpp" \
 '78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1' "$H06_MERGE_ROOT/source-assets/native-bank.bin" \
 '9caba1c548af78a7d14f35375f743ab1932381730d927c9b2e03d464ff067a4a' "$H06_CHARACTER_ROOT/reference/franchise.py" \
 '37d46952d8f0309e85722aa40879055b3e35ab96bc4555fa612bb83223d21f5c' "$H06_PIPELINE_ROOT/audit.py" | sha256sum --check -
python3 -B source_audit.py
printf '%s  %s\n' 'ecdf97635d0efad020846404d5d0edd4c12eb88e6714be05fc03c655fb4f6b6a' 'H06-optical-uv-sidecar.bin' | sha256sum --check -
python3 -B verify.py
g++ -pipe -std=c++17 -O2 -I "$H06_CHARACTER_ROOT/native" -I "$H06_MERGE_ROOT/merged" -I "$H06_MERGE_ROOT/base" probe.cpp -lz -o probe
python3 -B run.py

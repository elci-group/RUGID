#!/usr/bin/env bash
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"
N="${1:-/tmp/picc-cycle}";H="${2:-/tmp/teef-fullstack-1601/release/source/headers}";E="${3:-/tmp/astral-root-1443/erfa/erfa-2.0.1}"
T=$(mktemp -d /dev/shm/astral-isolation-XXXXXX)
"${CXX:-g++}" -std=c++17 -O2 -pthread -DASTRAL_USE_ERFA -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$N" -I"$H" -I"$E/src" "$D/isolate.cpp" -lz "$E/obj/liberfa.a" -lm -o "$T/probe"
(cd "$N"; PROOF=1 TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$PWD/fullstack-bank.bin" "$T/probe" . "$T" > "$D/reproduction.log")
/usr/bin/python3 "$D/compose-proof.py" "$T" "$D"

#!/usr/bin/env bash
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"
A=/tmp/layered-vehicle-glass/src
H=/tmp/teef-fullstack-1601/release/source/headers
P=/tmp/picc-cycle
bin="$(mktemp /tmp/sol-lens-probe.XXXXXX)"
trap 'rm -f "$bin"' EXIT
g++ -pipe -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$D" -I"$A" -I"$P" -I"$H" "$D/probe.cpp" -lz -lm -o "$bin"
(cd "$P"; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=/tmp/teef-fullstack-1601/fullstack-bank.bin "$bin")

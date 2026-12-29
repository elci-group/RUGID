#!/usr/bin/env bash
set -euo pipefail
B="$(cd "$(dirname "$0")" && pwd)"
C="$C3_ROOT"
BANK="$C/dep/scene/scene/fullstack-bank.bin"
export C3_ROOT
python "$B/c3-audit.py" > "$B/source-replay.log"
python "$B/patch.py"
cd "$C"; sha256sum -c native/dependency-pins.sha256
cd "$B"; (cd "$C"; sha256sum -c "$B/dependency-pins.sha256")
d="$(mktemp -d)"
I=(-I"$C/dep/paint/src" -I"$C/dep/scene/source" -I"$C/dep/scene/source/adapters" -I"$C/dep/scene/source/headers")
F=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${F[@]}" -DSOL_C3_PROBE -I"$B/patch" "${I[@]}" "$B/probe.cpp" -lz -o "$d/optic"
g++ "${F[@]}" -I"$C/native/adapter" "${I[@]}" "$B/probe.cpp" -lz -o "$d/original"
g++ "${F[@]}" -fsanitize=undefined -fno-sanitize-recover=all -DSOL_C3_PROBE -I"$B/patch" "${I[@]}" "$B/probe.cpp" -lz -o "$d/ubsan"
cd "$C/native"
export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$BANK" TEEF_VEHICLE_PAINT_MASKS="$PWD"
"$d/optic" pair > "$d/pair.raw"
"$d/optic" baseline > "$d/disabled.raw"
"$d/original" baseline > "$d/original.raw"
cmp "$d/disabled.raw" "$d/original.raw"
"$d/ubsan" pair > "$d/ubsan.raw"
cmp "$d/pair.raw" "$d/ubsan.raw"
printf '%s\n' "$d"

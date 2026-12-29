#!/usr/bin/env bash
set -euo pipefail
B="$(cd "$(dirname "$0")" && pwd)"
: "${MERGE:?}" "${VEHICLE_BASE:?}" "${VEHICLE_DEP:?}" "${EBUILD:?}" "${ETERRAIN:?}" "${MUSTANG_MESH:?}"
tmp="$(mktemp -d)"
flags=(-std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections)
g++ "${flags[@]}" -DSOL_WALL_PROBE -DEAST_BRICK_CANDIDATE -I"$B/wall" -I"$MERGE/merged" -I"$MERGE/base" "$B/wall/probe.cpp" -lz -o "$tmp/wall"
g++ "${flags[@]}" -DSOL_WALL_PROBE -I"$MERGE/merged" -I"$MERGE/base" "$B/wall/probe.cpp" -lz -o "$tmp/wall-original"
mkdir -p "$tmp/run"; ln -s "$MERGE/source-assets" "$tmp/run/assets"
(cd "$tmp/run"; export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$MERGE/source-assets/native-bank.bin"; "$tmp/wall" "$EBUILD" "$ETERRAIN" pair > pair.raw; "$tmp/wall-original" "$EBUILD" "$ETERRAIN" raw > original.raw; "$tmp/wall" "$EBUILD" "$ETERRAIN" raw > disabled.raw; cmp original.raw disabled.raw)
g++ "${flags[@]}" -DMUSTANG_PROBE -I"$B/vehicle" -I"$VEHICLE_DEP/source" -I"$VEHICLE_DEP/source/adapters" -I"$VEHICLE_DEP/source/headers" "$B/vehicle/probe.cpp" -lz -lm -o "$tmp/vehicle"
g++ "${flags[@]}" -I"$VEHICLE_BASE" -I"$VEHICLE_DEP/source" -I"$VEHICLE_DEP/source/adapters" -I"$VEHICLE_DEP/source/headers" "$B/vehicle/probe.cpp" -lz -lm -o "$tmp/vehicle-original"
mkdir -p "$tmp/fleet"; ln -s "$MUSTANG_MESH" "$tmp/fleet/Mustang.meshz"
(cd "$tmp/fleet"; export TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$VEHICLE_DEP/scene/fullstack-bank.bin"; "$tmp/vehicle" pair > pair.raw; "$tmp/vehicle-original" baseline > original.raw; "$tmp/vehicle" baseline > disabled.raw; cmp original.raw disabled.raw; "$tmp/vehicle-original" profiles > old-profiles.raw; "$tmp/vehicle" profiles > new-profiles.raw; cmp old-profiles.raw new-profiles.raw)
echo "PASS, raw results retained under $tmp"

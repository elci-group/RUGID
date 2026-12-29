#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
d=$(mktemp -d)
trap 'rm -rf "$d"' EXIT
: "${RUSTC:=rustc}" "${CXX:=c++}"
for where in vehicle/vehicle_crumple vehicle/vehicle_mounts vehicle/contact_stack morphology/texmat_shatter stratification/laminate; do
 "$RUSTC" --edition 2021 --test "experiments/$where.rs" -o "$d/test"
 "$d/test"
done
for where in vehicle/vehicle_crumple vehicle/vehicle_mounts; do
 "$RUSTC" --edition 2021 -O --crate-type lib --emit=obj -C panic=abort "experiments/$where.rs" -o "$d/$(basename "$where").o"
done
"$CXX" -std=c++17 -O2 -DTEEF_ZONAL_CRUMPLE -DTEEF_STRUCTURAL_MOUNTS experiments/vehicle/diff-contract.cpp "$d/vehicle_crumple.o" "$d/vehicle_mounts.o" -o "$d/diffs"
"$d/diffs"
PYTHONDONTWRITEBYTECODE=1 python3 -m unittest discover -s experiments/morphology -p 'test_*.py' -v

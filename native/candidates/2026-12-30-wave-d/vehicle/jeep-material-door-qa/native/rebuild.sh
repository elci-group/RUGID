#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
: "${JEEP_PAINT_ARCHIVE:?Path to the exact historical TEEF-Vehicle-Bonded-Paint-Native-HOLD.zip}"
: "${JEEP_SCENE_ARCHIVE:?Path to the exact historical TEEF-Piccadilly-Astral-Luminar-Full-Stack-4K-HOLD.zip}"
: "${JEEP_FLEET_ARCHIVE:?Path to the exact historical TEEF-Piccadilly-24H-Native-Source-HOLD.zip}"
mkdir -p dep/paint dep/scene native/adapter native/optic-adapter native/axis-qa
unzip -oq "$JEEP_PAINT_ARCHIVE" 'src/*' -d dep/paint
unzip -oq "$JEEP_SCENE_ARCHIVE" 'source/*' 'scene/fullstack-bank.bin' -d dep/scene
unzip -p "$JEEP_FLEET_ARCHIVE" fleet-data.hpp > dep/scene/source/fleet-data.hpp
sha256sum -c native/dependency-pins.sha256
python3 native/apply_glass.py
python3 native/axis_patch.py
g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Inative/adapter -Idep/paint/src -Idep/scene/source -Idep/scene/source/adapters -Idep/scene/source/headers native/adapter/native-glass-test.cpp -lz -o native/probe-glass
cd native; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$ROOT/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$PWD" ./probe-glass
cd "$ROOT"
python3 native/make_optic_test.py
python3 native/axis_optic_patch.py
g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Inative/optic-adapter -Inative/adapter -Idep/paint/src -Idep/scene/source -Idep/scene/source/adapters -Idep/scene/source/headers native/optic-adapter/optic-test.cpp -lz -o native/probe-optic
(cd native; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$ROOT/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$PWD" ./probe-optic)
python3 scripts/guard-test.py
python3 scripts/optic_gate.py
cd "$ROOT"
python3 scripts/axis-witness.py
python3 native/make_axis_audit.py
g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Inative/axis-qa -Inative/adapter -Idep/paint/src -Idep/scene/source -Idep/scene/source/adapters -Idep/scene/source/headers native/axis-test.cpp -lz -o native/probe-axis
(cd native; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$ROOT/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$PWD" ./probe-axis)

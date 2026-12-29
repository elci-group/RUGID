#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
cd "$ROOT"
: "${A2_PAINT_ARCHIVE:?Path to the exact historical TEEF-Vehicle-Bonded-Paint-Native-HOLD.zip}"
: "${A2_SCENE_ARCHIVE:?Path to the exact historical TEEF-Piccadilly-Astral-Luminar-Full-Stack-4K-HOLD.zip}"
: "${A2_FLEET_ARCHIVE:?Path to the exact historical TEEF-Piccadilly-24H-Native-Source-HOLD.zip}"
mkdir -p dep/paint dep/scene native/adapter
unzip -oq "$A2_PAINT_ARCHIVE" 'src/*' -d dep/paint
unzip -oq "$A2_SCENE_ARCHIVE" 'source/*' 'scene/fullstack-bank.bin' -d dep/scene
unzip -p "$A2_FLEET_ARCHIVE" fleet-data.hpp > dep/scene/source/fleet-data.hpp
sha256sum -c native/dependency-pins.sha256
python3 native/apply_glass.py
g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Inative/adapter -Idep/paint/src -Idep/scene/source -Idep/scene/source/adapters -Idep/scene/source/headers native/adapter/native-glass-test.cpp -lz -o native/probe-glass
cd native; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$ROOT/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$PWD" ./probe-glass

#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd);cd "$ROOT"
sha256sum -c native/dependency-pins.sha256
sha256sum -c native/host-pins.sha256
g++ -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -Inative/adapter -Idep/paint/src -Idep/scene/source -Idep/scene/source/adapters -Idep/scene/source/headers native/adapter/native-glass-test.cpp -lz -o native/probe-glass
(cd native; TEEF_TEXMAT=1 TEEF_TEXMAT_BANK="$ROOT/dep/scene/scene/fullstack-bank.bin" TEEF_VEHICLE_PAINT_MASKS="$PWD" ./probe-glass)
python3 scripts/guard-test.py

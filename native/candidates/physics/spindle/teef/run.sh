#!/usr/bin/env bash
set -euo pipefail
here=$(cd "$(dirname "$0")";pwd)
root="$(dirname "$here")"
src=${TEEF_SOURCE:-$(cat /tmp/teef-active-gameplay-source)}
sdk=${TEEF_SDL_INCLUDE:-/tmp/teef-integration.phZSN3/host-include}
out=${1:-"$root/evidence"}
mkdir -p "$out"
out=$(realpath "$out")
export SDL_VIDEODRIVER=offscreen TEEF_TOUGH_WORLD=1 MESA_GLES_VERSION_OVERRIDE=2.0
d=$(mktemp -d /dev/shm/spindle-coupled.XXXXXX)
export TMPDIR="$d"
trap 'rm -rf "$d"' EXIT
mkdir "$d"/{live,replay}
if [[ -z ${RUSTC:-} ]]; then
  if command -v rustc >/dev/null; then RUSTC=$(command -v rustc);
  else
     tool=$(cat /tmp/studio-native-current)
     export CARGO_HOME="$tool/cargo" RUSTUP_HOME="$tool/rustup"
     RUSTC="$tool/cargo/bin/rustc"
  fi
fi
cd "$src"
cp -L game.cpp "$d/base.cpp"
patch -s -o "$d/game.cpp" "$d/base.cpp" "$here/game.patch"
cp "$here/spindle_render.hpp" "$d"
python3 "$here/make-live.py" "$d/spindle_render.hpp" "$d/game.cpp"
"$RUSTC" --edition=2024 -O -A dead_code --crate-type=staticlib "$root/tools/spindle-live-ffi.rs" -o "$d/libspindle.a"
"$RUSTC" --edition=2021 --crate-type=lib -C opt-level=3 -C panic=abort -C relocation-model=pic -C no-redzone=yes --emit=obj haute_exact.rs -o "$d/haute.o"
c++ -std=gnu++17 -pipe -O2 -pthread -ffast-math -DTEEF_HAUTE_EXACT -I "$src" -I "$sdk" "$d/game.cpp" rugid.o "$d/haute.o" "$d/libspindle.a" -l:libSDL2-2.0.so.0 -l:libGLESv2.so.2 -lz -ldl -o "$d/teef"
"$d/teef" spindle-weather-live "$d/live" | tee "$out/live.csv"
if [[ ${SPINDLE_PARITY:-1} == 1 ]]; then
  RUSTC="$RUSTC" "$root/tools/run-core.sh" --export "$d/flag.spn" > "$out/export.log"
  "$d/teef" spindle-weather-proof "$d/flag.spn" "$d/replay" | tee "$out/replay.csv"
  for f in "$d/live/"*.ppm; do cmp "$f" "$d/replay/${f##*/}"; done
  echo "PASS: all eight native live and replay RGB images match byte-for-byte" | tee "$out/live-replay-parity.log"
fi

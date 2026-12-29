#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
v="$(realpath "$1")"
p="$(realpath "$2")"
python3 build.py "$v" "$p"
for pair in "deployed|$v" "p0-stage|$p"; do
  k="${pair%%|*}"; d="${pair#*|}"
  tmp="$(mktemp -d)"
  mkdir -p "$tmp/dist"
  cp "$d/game.js" "$tmp/dist/game.js"
  abs="$PWD/patches/SOL-roster-$k.patch"
  ( cd "$tmp"; git apply --check "$abs"; git apply "$abs" )
  cmp "$tmp/dist/game.js" "game-$k.js"
  cmp "$tmp/dist/sol-vehicle-intake.js" sol-vehicle-intake.js
  mv "$tmp" "$tmp.verified"
done
node --max-old-space-size=160 --experimental-vm-modules verify.mjs "$v" "$p" "${3:-}" "${4:-}" "${5:-}" 2>&1 | tee evidence/test.log

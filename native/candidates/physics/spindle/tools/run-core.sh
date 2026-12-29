#!/usr/bin/env bash
set -euo pipefail
core=$(cd "$(dirname "$0")/..";pwd)
if [[ -z ${RUSTC:-} ]]; then
  if command -v rustc >/dev/null; then RUSTC=$(command -v rustc);
  else
     tool=$(cat /tmp/studio-native-current)
     export CARGO_HOME="$tool/cargo" RUSTUP_HOME="$tool/rustup"
     RUSTC="$tool/cargo/bin/rustc"
  fi
fi
root=$(mktemp -d "${TMPDIR:-/tmp}/spindle-core.XXXXXX")
trap 'rm -rf "$root"' EXIT
# Same library module and same CLI sources, independently of graphical deps.
printf 'pub mod physics { #[path="%s/src/physics/spindle.rs"] pub mod spindle; }\n' "$core" > "$root/lib.rs"
if [[ ${1:-} == --test ]]; then
  "$RUSTC" --edition=2024 -O --test "$core/src/physics/spindle.rs" -o "$root/test"
  "$root/test" --test-threads=1
else
  "$RUSTC" --edition=2024 -O --crate-name=rugid --crate-type=rlib "$root/lib.rs" -o "$root/librugid.rlib"
  "$RUSTC" --edition=2024 -O --extern "rugid=$root/librugid.rlib" "$core/src/bin/spindle_flag.rs" -o "$root/spindle_flag"
  "$root/spindle_flag" "$@"
fi

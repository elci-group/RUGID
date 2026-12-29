#!/bin/sh
# Build the exact same contact kernel at opt-level 3 without the GUI.
set -eu
root=$(CDPATH='' cd -- "$(dirname -- "$0")/.." && pwd)
dir=$(mktemp -d)
trap 'rm -rf "$dir"' EXIT
# The independent prefix defines the real CellId at the pinned revision.
head -24 "$root/src/cell.rs" > "$dir/cell.rs"
cp "$root/src/geometry3d.rs" "$dir/geometry3d.rs"
cp "$root/src/physics/gameplay.rs" "$dir/gameplay.rs"
sed '1d' "$root/examples/gameplay_moving_contacts.rs" > "$dir/example.rs"
cat > "$dir/main.rs" <<'RUST'
extern crate self as rugid;
pub mod cell;
pub mod geometry3d;
pub mod gameplay;
pub mod physics { pub use crate::gameplay; }
include!("example.rs");
RUST
rustc --edition 2024 -C opt-level=3 --crate-name rugid_moving_bench "$dir/main.rs" -o "$dir/bench"
"$dir/bench"

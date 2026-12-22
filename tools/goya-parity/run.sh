#!/bin/bash
# Compare RUGID's reading of @ontology scenes with Goya's: see src/main.rs.
# Any arguments are scenes to compare in place of Goya's own.
set -euo pipefail

# The Goya that RUGID matches. To adopt a newer one, change this, and make RUGID
# agree with whatever the comparison then reports.
revision=25beda9278e5603cff4c1f9efe8562143c6d1a25

here=$(cd "$(dirname "$0")" && pwd)
goya=$here/goya
if [ ! -d "$goya/.git" ]; then
    git init --quiet "$goya"
    git -C "$goya" remote add origin https://github.com/elci-group/goya
fi
if [ "$(git -C "$goya" rev-parse --verify --quiet HEAD)" != "$revision" ]; then
    git -C "$goya" fetch --quiet --depth 1 origin "$revision"
    git -C "$goya" checkout --quiet --detach FETCH_HEAD
fi
cargo run --quiet --release --locked --manifest-path "$here/Cargo.toml" -- "$@"

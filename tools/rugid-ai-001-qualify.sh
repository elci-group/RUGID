#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
# Use a single locked Rust dependency graph; outside this repo the caller can
# set CARGO_NET_OFFLINE=1 or select a warmed CARGO_TARGET_DIR.
cargo test --locked --no-default-features --lib --test asset_ingestion
cargo build --locked --no-default-features --bin rugid_asset
python3 tools/rugid-ai-001-visual.py "${CARGO_TARGET_DIR:-target}/debug/rugid_asset"

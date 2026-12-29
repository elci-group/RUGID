# RUGID gameplay physics: static contact qualification
Apply RUGID-Gameplay-Physics.patch to RUGID commit `1660da7d0d5ac620ec0935bebbb79aae9e6db97a`. This is a cumulative replacement for the previous RUGID-only doorway patch, which it includes. It does not replace the separate Gavi texture patch. No source was pushed.

```sh
git apply --check RUGID-Gameplay-Physics.patch
git apply RUGID-Gameplay-Physics.patch
cargo test --locked --no-default-features --lib --test asset_ingestion --test gameplay_physics
cargo run --release --locked --no-default-features --example gameplay_physics -- --ticks 14400
deliver --spec deliver-rugid-physics.toml --strict
```

Use the Rust and platform prerequisites in the RUGID README. See RUGID-PHYSICS-001.md for API, measured Linux results and the next gate. Neither PS4 nor the Teef game was tested. This slice does not implement collisions among moving bodies.

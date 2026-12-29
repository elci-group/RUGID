# RUGID moving-body contacts
Apply RUGID-Moving-Contacts.patch to RUGID commit
`1660da7d0d5ac620ec0935bebbb79aae9e6db97a`. This is an additive patch for
an opt-in API and is not a replacement for the static AABB/Vault patch.

Inspect the diff, check it with `git apply --check`, apply, then run
`deliver --spec deliver-rugid-moving.toml --strict`. The equivalent
commands are `cargo test --locked --no-default-features --lib` and
`sh tools/rugid-moving-bench.sh`. The Cargo example can also be run
with `cargo run --locked --no-default-features --release --example gameplay_moving_contacts` on a host with sufficient build space.

No repository changes were published. This qualifies moving spheres,
stationary spherical anchors, and static planes, not mixed baked box
contacts, bike articulation, Teef or PS4.

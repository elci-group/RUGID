# HauteTAP 0.1

HauteTAP is an optional Rust companion, not a game engine. RUGID supplies
the already-resolved physics pose. HauteTAP supplies an immutable material
sample and visual placement. Rendering or upload is a separate consumer.

## Build against RUGID

This release is a source overlay for RUGID commit
`1660da7d0d5ac620ec0935bebbb79aae9e6db97a`. Copy **the contents**
of the bundle's `overlay/` to a clean checkout of that commit. This
includes the Cargo manifest and lock, the new bridge, the opt-in
module declaration and example. Review before applying to a dirty tree.

```sh
cargo run --locked --no-default-features --features haute-tap \
  --example haute_tap_demo -- ./haute-preview
cargo test --locked --no-default-features --features haute-tap \
  --lib --example haute_tap_demo
cargo check --locked --no-default-features --lib
```

The demo emits a real `.gva` and a parent-bound `.gvi` plus three
PPM captures. The preview rasterizer in the example is an orthographic
reference consumer of the actual adapter, not RUGID's stock renderer.
Texture data does not change the physics trajectory or collision state.

## Interfaces

- `Tap::add_gva` and `Tap::add_gvi` keep a bounded in-memory library of
  native vector material sources and certified inventory files. The
  application must supply the expected GVI parent binding independently
  from its material manifest. `Tap::state` creates a selection key.
- `Demand::approaching` estimates arrival at a preload radius from two
  distances. The title can also submit its own estimates and actual
  visibility. `Tap::pump` orders visible material, ETA, projected area
  and stable key; duplicate requests collapse to their best priority.
  It retains higher-ranked textures and evicts lower-ranked entries
  within the byte cap. Pump outside the physics/render callback.
- `rugid::haute::Binding` checks borrowed RGD mesh data once. `view`
  builds a render packet with the original indices, local positions
  and UVs plus a bounded translation from RUGID's existing PhysicsState
  and the visual offset. Missing material is explicitly represented
  by a fallback colour. No collider ownership or mesh rewrite.
- The core is independent of RUGID; only the feature-gated adapter
  knows `PhysicsState`, `RgdMeshChunk`, or RUGID's types. The optional
  package is absent from the default compiled dependency path.

## Budgets and qualification

Up to 256 library items, 512 requests per pump, 2 MiB per encoded
source, a configurable encoded/cache byte ceiling (at most 32 MiB each),
at most 256 pixels on a texture side, and 1–8 conversions per pump.
Counts are owned encoded and resident RGBA payloads, not process RSS;
the canonical CPU rasterizer uses bounded temporary allocation separate
from the resident cache. Rectangular assets reserve square capacity
conservatively before decode. Asset replacement and renderer cache
handoffs are intentionally out of scope for this first version.

Pinned Goya codec and graphics libraries are vendored at
`014a65ebbf3a99fb438141a2ee123cb99b5b6042`. Their upstream Rust source
is unmodified; standalone manifest fields replace workspace inheritance.
Goya's licensing notices are included in `vendor/`.

This release demonstrates texture preparation, translated visual
geometry, UV application, and predictive material admission on Linux.
It does not implement rotation, skinning, geometry reconstruction from
images, asynchronous streaming, GPU uploads/VRAM management, or
PS4-specific residency. The next gate is a renderer backend that
accepts these draw packets and accounts for actual resident GPU bytes
separately; RUGID's physics should remain untouched.

The Linux x86-64 executable in `bin/` runs the reference demo without a
Rust install. Give it a directory as its first argument to emit the
sample assets and captures. Results: 119 RUGID library tests and four
HauteTAP integration tests passed. In the paired 1,200-tick control,
physics states matched every tick; two material states occupied 8,192
bytes of retained RGBA. The stress value is for two 32×32 sample
textures, not a claim about whole-game memory.

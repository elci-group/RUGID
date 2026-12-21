# RUGID

RUGID is a Rust-based vector physics engine and GUI framework with a custom scene description language called **RDF** (RUGID Definition File). It supports multiple rendering backends (Headless, WGPU) and includes an observer-centric physics solver (OCRS), aerodynamics, fluid, optics, and relativity modules.

## Prerequisites

- **Rust Toolchain**: Install via [rustup](https://rustup.rs). A recent stable toolchain (rustc >= 1.85, edition 2024) is required.
- **System Dependencies** (Linux): `libx11-dev`, `libwayland-dev`, `libxkbcommon-dev` (standard winit deps). Windows/macOS need only standard build tools.

## Quickstart

```bash
# Build the library and all binaries (wgpu enabled by default)
cargo build

# Run the unit test suite
cargo test

# Run the main demo (headless: generates SVG frames in output/)
cargo run
```

### Rendering an RDF Scene

The `rdf_render` binary renders the scene in `demo.rdf` to an SVG file, fully headless (no display required):

```bash
cargo run --bin rdf_render
# writes rdf_output.svg in the current directory
```

## Feature Flags

- `wgpu` (default): hardware-accelerated WGPU backend.
- `rgpum`: experimental dynamic-Vulkan platform (requires the `libloading` crate and a Vulkan-capable GPU at runtime). Build with `cargo build --features rgpum`; the `rgpum_test` binary is only built when this feature is on.
- `--no-default-features`: builds the headless-only configuration.

## Further Reading

- [RUNNING.md](RUNNING.md) — running windowed apps, GPU troubleshooting, headless environment notes.
- [docs/book/](docs/book/) — the RUGID documentation book.

## Anti-parallelism in rigid-body physics

Use `PhysicsSystem::new()` and `register` to create bodies. Re-registering a
cell cancels its pending transitions. The runtime advances 16 ms per tick,
but each body moves only during its own free intervals. For example, given
a detected collision and a supported positive-mass sweet, schedule the
arrival of the disturbance and then transfer momentum at the same instant.

```rust
use rugid::{cell::CellId, geometry3d::Point3D, physics::*};
use std::time::Duration;

fn release(p: &mut PhysicsSystem, sweet: CellId, hit: &CollisionEvent,
           travel: Duration) -> Result<(), TimingError> {
    let step = Duration::from_millis(16);
    p.schedule(sweet, Duration::ZERO, Transition::Support)?;
    p.schedule_from_impact(sweet, hit, step, travel, Transition::Release)?;
    p.schedule_from_impact(sweet, hit, step, travel,
        Transition::Impulse(Point3D::new(0.02, 0.0, 0.0)))?;
    Ok(())
}
```

Supply a sweep beginning at the current clock and a propagation delay for
each path. Call this once per sweet before advancing the world. The caller
determines contact, material travel time and impulse. The timeline does
not infer fracture or solve coupled contacts. Inspect `last_events()` after
each advance for timestamps including the end boundary. Equal-time actions
on one body run in submission order. A supported body absorbs impulses.

Use `advance(Duration)` for precise boundaries. The clock uses nanoseconds
and body vectors remain f32. Free motion now uses constant acceleration
over each segment, including steps without events. This changes positions
relative to the former velocity-first Euler update. Reapply continuous
forces each step.

# Spindle P0 for RUGID
A material-driven woven flag in the native TEEF renderer. The **live** mode
links the Rust solver directly into the process, advances a fixed-step cloth
fixture and submits the current surface to the same Tough ES2 depth buffer as
the pole and world. It does not load an animation. The independent SPN1 mode
exists for trace replay, visual regression and light A/B.

## Use it
- `./install-rugid.sh /path/to/RUGID` adds `rugid::physics::spindle` and the
  `spindle_flag` demo CLI to an existing checkout. It refuses to overwrite
  different source files. The current local combined-physics checkout already
  has this overlay.
- In that checkout: `cargo test --locked --no-default-features --lib physics::spindle`
  and `cargo run --locked --release --no-default-features --bin spindle_flag -- --bench`.
- No GUI dependencies are needed by the solver itself. Run
  `./tools/run-core.sh --test`, `./tools/run-core.sh --bench`, or
  `./tools/run-core.sh --export /path/flag.spn` to compile the exact same
  production module and demo source through rustc.
- On Linux, point `TEEF_SOURCE` at the textured Hackney TEEF checkout,
  `TEEF_SDL_INCLUDE` at the parent of its SDL2 headers, and optionally set
  `RUSTC`. Run `./teef/run.sh /path/for/results`. The host requires SDL2 and
  GLESv2 libraries and a valid display backend; the script selects offscreen
  ES2. It stages the patch rather than editing TEEF's original source. The
  hosted runner uses /dev/shm for temporary compiler and frame files.
- The executable modes are `spindle-weather-live OUTPUT_DIR` and
  `spindle-weather-proof INPUT.spn OUTPUT_DIR`. Both drive the same benchmark
  and keep the existing environment LUMINAR enabled on both sides of the cloth
  lighting comparison. The live fixture is deliberately isolated from ordinary
  gameplay, not a city-wide flag rollout.

## Simulation
A 1.5 m × 1 m side-mounted flag with held hoist vertices, fixed 120 Hz updates,
gravity, spatially varying wind pressure, drag and damping. Yarn direction
sets different warp/weft compliance. Diagonal links represent bias/shear and
longer local links approximate bending. Tension-only coarse links transmit
load across the cloth. A bounded yarn-length correction follows the
[XPBD](https://mmacklin.com/xpbd.pdf) solver passes. Surface moisture changes
mass, damping, stiffness, diffuse response and roughness. The fixture uses a
2 s settling ramp followed by 12 s of breeze, gusts, gusts plus rain up to
24 mm/h, then a wind-direction change and drying. The renderer computes normals
from the current pose and uses the existing LUMINAR projection, visibility and
highlight helpers for a local lamp. Rain is physical input and surface state,
not a rendered shower or droplet simulation.

Two reference profiles are provided: plain-weave flag polyester and cotton
canvas. Yarn counts/diameters are prototype metadata for subsequent material
calibration; threads are not separately discretised and the presets are not
laboratory datasets. This first version assumes uniform moisture, applies a
gust impulse guard, and does not handle cloth self-collision, pole wrapping,
garment-body contact, fibre breakage or measured wet optics. The exposed mesh,
weather and optics interfaces leave room for those improvements.

## Timing boundaries and build status
Native Linux host, AMD EPYC 9V74. Rust solver numbers time fixed-step updates
only (exclude file writing, statistics, mesh readout and rendering). Three
scaling trials repeat the 1,440-step weather schedule after settling; one dry
and one cotton control repeat the wind profile. The live and replay 1080p ES2
runs use Mesa llvmpipe. Render timings bracket the measured call through
`glFinish`, excluding readback, and are not hardware GPU-stage timing or
in-game frame rate. A/B is rate-unlimited with alternating render order.
See BENCHMARK.md and evidence files for repeatability, timings and limits.

The local RUGID module export, focused Rust solver tests and actual linked
TEEF entry were checked. The full locked RUGID Cargo build could not complete
offline because the host lacks a pinned crate archive (first reported:
`ab_glyph 0.2.32`); no dependency was substituted. No repo push or on-console
PS4 profiling was performed.

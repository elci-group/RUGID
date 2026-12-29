# RUGID Boing 0.1.0

Standalone four-corner ride model. Open Boing-Lab.html offline to compare captured traces. Choose the same vehicle in two sessions with the diagonal bump and failed damper to isolate damper loss. Presets differ in geometry and mass as well as tuning.

## Build and test

Run `make clean all` with GNU Make and a C++17 compiler on Linux. A Linux x86-64 static archive is included. Link C clients with libboing.a and -lm. Run `make sanitize` for ASan and UBSan. This sandbox required `ASAN_OPTIONS=detect_leaks=0 make sanitize` because of tracing restrictions. See results.txt and sanitizer.txt. The benchmark includes input generation and checks on a shared host. No renderer, broadphase, traffic or console workload was measured.

Run `make viewer` with Python 3 to regenerate the lab from the library, then `node verify.cjs` for simulated DOM checks. The four scenarios use prescribed wheel timing at 240 Hz with 120 Hz capture. Across vehicles this holds the wheel excitation timing fixed, not the driving speed. Scrubbing displays endpoint samples and can miss intervening peaks.

## RUGID integration

The Rust 2024 adapter is supplied for testing with `cargo test` on Linux with a native C++ toolchain. It has not been compiled here. Place this folder at crates/boing and add `rugid-boing = { path = "crates/boing" }` under the host dependencies. In src/physics/mod.rs expose `pub use rugid_boing as boing;`. No upstream files have been changed.

```rust
use rugid_boing::{Input, Profile, Setup, State};
let mut car = Setup::preset(Profile::Comfort);
let mut state = State::default();
let start = Input::flat(); // default zeroed Input would disable every damper
let mut end = start;
end.road[0] = 0.003;
let sample = car.step(&mut state, &start, &end, 1.0/240.0).unwrap();
assert!(sample.normal[0] > 0.0);
```

Call once per physics interval with previous and next samples. For shared-world rollback, step a copy and commit it with the world. Cache the last input alongside state. Reject a failed tick and report it. Keep a single owner of heave, pitch, roll and hub heights. Do not apply the returned forces again to those degrees of freedom. The host supplies longitudinal and lateral acceleration, steering, yaw and road sampling. Feed the returned per-wheel normal loads into the host traction model. The simulation clock is independent of presentation. Split at road discontinuities and use 240 Hz or faster input for impacts.

## Physical model and tuning

Coordinates are relative to unloaded vehicle equilibrium under gravity. Up, forward acceleration and left acceleration are positive. Positive pitch raises the nose and positive roll raises the left. Wheel order FL FR RL RR. Travel is hub height minus body mount height, positive in compression. Input heights are relative to a shared flat datum. Payload is additional kg at the sprung CG with fixed inertia. The nominal sprung mass excludes hubs. Forces are N, distances m, angles radians, time seconds. Anti-roll rates are N/m of differential wheel travel. Bump and droop stops add quadratic force in N/m² beyond their thresholds. Damper heat is excess K with capacity J/K and cooling W/K. Health ranges from zero to one. Fade starts 45 K above ambient, with a minimum thermal multiplier of 0.35.

For a TexMat-derived component supply effective force samples, e.g. set a corner's spring to Curve{0.08,1200,2600,6800} for 40, 80 and 160 mm shaft displacement. The solver adds the equilibrium preload separately. Use nondecreasing positive magnitudes. Damper knots use shaft m/s, tyre knots use absolute compression in m. Motion ratio is shaft travel per wheel travel, applied to displacement and force. Tyre preload must fit the table. Preserve rest calibration across a run. No native TexMat file reader or material homogenisation is included.

Seven mechanical coordinates plus four thermal states use classical RK4 with a maximum internal interval of 1/960 s. Tyres provide unilateral elastic support. The model linearises body angles and rejects excursions at 0.5 rad. Input guards in boing.cpp reject invalid tables and gross excursions. They cannot guarantee stability for arbitrary stiff configurations. Check convergence with smaller time steps before using custom assemblies. No exact impact timing, 3D linkage kinematics, wheel spin, active hydraulics, fracture or measured vehicle calibration. The six profiles are illustrative. Replay equality was checked within one build only.

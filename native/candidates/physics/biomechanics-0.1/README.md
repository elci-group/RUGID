# RUGID Biomechanics 0.1

An active, particle-based character solver for physical animation. The controller requests a pose, opposing muscle groups apply torques and the constraint solver resolves the resulting motion. This is a research prototype for gameplay. Parameters are illustrative and uncalibrated.

## Run in isolation

Use Rust 2024 with Cargo. The bundled lab uses a three-field Point3D adapter to keep the harness small. The original verification run used the fetched RUGID geometry3d.rs. Both ran all 12 biomechanics tests.

    cargo test --locked --release
    cargo run --locked --release --example bench
    cargo run --locked --release --example sweep > repeat.csv

## Integrate

From the root of elci-group/RUGID, substitute the package location in these commands.

    git apply --check /path/to/RUGID-biomechanics.patch
    git apply /path/to/RUGID-biomechanics.patch
    cargo test --no-default-features --lib physics::biomechanics

The patch adds src/physics/biomechanics.rs and exports it from src/physics/mod.rs. It was checked against mod.rs blob ce243037dd747e97b07dfa005c6a6b410314278a. RUGID already declares nalgebra 0.32. Keep the lab manifest and adapter outside the engine. Full engine compilation, Teef character binding, console testing and remote publication are outstanding.

## Host loop

```rust
use rugid::physics::biomechanics::{Body, Error, Joint, Plane, V};
fn tick(actor: &mut Body, shove: bool) -> Result<(), Error> {
    let mut intent = actor.standing();
    if shove {
        actor.impulse(Joint::Chest, V::x() * 10.)?;
    }
    intent.recruit[2] = [0.25, 0.0];
    let report = actor.step(&intent, &[Plane::default()])?;
    let joints = actor.points();
    // Retarget joints to your skeleton. Use report.margin for recovery planning.
    Ok(())
}
```

Create each actor once with Body::new(1.8, 75., V::zeros()). Run 120 ticks per simulated second with a fixed accumulator. Interpolate point positions for display. Apply each external impulse once. Use local metres and kilograms, Y up and Z forward. Rebase large worlds in the host. Plane interiors obey normal dot position >= offset, with unit normals. A rejected tick leaves the pre-step state intact, including impulses already delivered. Correct invalid contacts before retrying.

- Pose uses the Joint enum order. Rotate targets consistently with actor heading. Translation cancels from internal actuation. reach sets a two-link target using a bend pole and reports unreachable distance. Anchors instead use world positions and exert external force. For a moving bike apply the opposite anchor_ns impulse to the matching bike point once per tick.
- Global effort filters pose activation. Six recruitment pairs control left/right knees, elbows and ankles. Each pair takes flexion then extension in [0,1]. Capacity scales local actuation and attachment strength. Passive links still transmit load. The final wrench projection redistributes forces across the body. Zero capacity does not sever a limb.
- Muscle torque combines activation lag, available reserve, an angle envelope and shortening speed. Torque maps to three particle forces through the angle gradient. The pose controller has a separate fatigue state. drive_work_j sums positive local actuator work and excludes attachments. It is a gameplay signal.
- Each tick uses 16 alternating constraint passes, 26 compliant distance links, unsigned chord limits, non-neighbour sphere separation and accumulated normal and Coulomb friction reactions. Up to eight static planes apply globally. Reaction vectors are per joint in N·s. Divide by DT to obtain mean force over one tick.
- Balance uses previous foot contacts and shifts pressure across heel/toe points. The capture estimate uses horizontal COM velocity scaled by sqrt(height / gravity). Margin samples 32 support directions in metres. Negative means the estimate extends outside support. None means no foot support. Treat this as a flat-ground indicator. The pressure heuristic can load an unsupported toe during partial contact.

## Evidence and boundaries

verification.txt records a release run with rustc 1.101.0 on a virtualised Intel Xeon Platinum 8573C. The benchmark averages 12,000 single-actor ticks including occasional logging. Body size excludes stack temporaries, host and renderer. It is a throughput sample without a frame-time guarantee.

sweep.csv contains 45 six-second runs across three heights and three masses. A lateral chest impulse arrives after two seconds. Recovery at six seconds requires COM above half standing height, positive support margin and COM speed under 0.05 m/s. Recovery counts were 9/9 at 0, 3 and 10 N·s, 8/9 at 20 and 1/9 at 40. These outcomes characterise the preset only.

The rig lacks axial rotations, signed hinge stops, articulated segment inertia, tendon dynamics, terrain mesh collision, continuous collision detection, gait generation and automatic recovery steps. Spheres can miss segment crossings. Test high-energy transitions before enabling gameplay. Replay equality was checked within one build only. Next validation should compare joint angles, planted-foot slip and ground reactions against recorded movement, then measure PS4 frame-time distributions with crowds.

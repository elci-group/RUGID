# RUGID moving-body contact gate

Opt-in Rust API: `physics::gameplay::GameplayWorld`. Register bodies
with stable `CellId` values and SI positions, radii, mass and velocity;
set gravity (default is zero); call `step(dt)` on the same fixed-clock
input stream used by gameplay. A zero-mass sphere is an anchor. Fixed
inward-facing planes and anchors participate on the same time-of-impact
clock as moving sphere pairs.

- Relative-motion spherical CCD resolves the earliest impact before
  advancing the unused portion of the tick. It tests missed corners of
  the swept broadphase, and pure tangencies do not transfer an impulse.
- Mass splits positional correction and the impulse; restitution is the
  lower of the two materials, friction uses their geometric mean and a
  Coulomb impulse cap. This is linear response only, with no rolling
  friction or spin. Low closing speed suppresses bounce.
- Swept intervals are sorted on the dominant axis; other axes are
  checked before the exact narrow phase. Equal times resolve in stable
  ID order. Use recorded contacts, impulses and timestamps to replay
  behavior. The deterministic claim is for the same pinned build/host.
- The limits are 1,024 spheres, 16 planes, 512 contacts and 100,000
  candidate checks in a step of at most 0.1 s. An impossible starting
  geometry or overload returns an error and **does not advance** any
  body, so a game must handle that error and may choose to reduce the
  step without treating it as extra elapsed time. Do not silently
  ignore the result. World positions/velocities are bounded to ±100 km
  and ±100 km/s per axis; calculations are f64 internally.
- This is a separate solver, not wired into the earlier static AABB/Vault
  solver or the default RDF runtime. It has no moving convex meshes,
  stacking/contact manifolds, articulation, tyre contact model or
  console qualification.

## Acceptance

`deliver --spec deliver-rugid-moving.toml --strict`

The library suite covers fast crossing, grazing misses, equal- and
unequal-mass impulses, a moving pair and fixed obstacle above a floor,
stationary overlap, Z-aligned sparse loads and atomic overload rejection.
The timed harness builds the exact module at opt-level 3 with the
unchanged RUGID geometry and identifier types, then runs two same-host
replays with opposite registration orders. It checks every lane for
missed contacts/tunnelling and compares its replay fingerprint. It is
not a title frame, console, or dense-scrum benchmark.

Next: merge the moving-pair chronology with cooked static AABBs, qualify
resting multi-contact islands, and then test an articulated wheel and
suspension model before enabling bike handling in a game.

### Reference result (Linux, 19 Dec 2026)

Two 14,400-tick runs at 120 Hz, with 128 moving spheres and 128 anchored
spheres in 64 isolated lanes. Both runs reported 32,896 contacts with
identical contact times/IDs and sampled state replay fingerprints
(`017f412e3399e2e4`). No lane crossed or violated its boundary. The
optimized module-only p99 step was 0.687–0.689 ms, max 2.519–3.195 ms.
The library gate passed 126 tests with no skips. These are synthetic
workload numbers, not a promise for a simultaneous collision pile-up.

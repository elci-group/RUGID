# RUGID-PHYSICS-001: dependable gameplay contacts
**Status:** opt-in static contact slice. Linux x86-64 validation only.

## Contract
- Scope: moving world-space spheres versus fixed AABBs and half-space planes. Assets are cooked before runtime; shape opt-in is explicit. Render geometry and collision proxies remain separate.
- Keep a fixed caller-owned tick (1/120 s in the load test). Public `step` reports rejected invalid timesteps and bad body inputs; valid steps are >0 and ≤0.1 seconds. The same contact path is used by `tick`. Ordinary position-only bodies keep force integration without contact unless registered via `set_sphere`.
- Use a reproducible static bounding-volume hierarchy. Infinite planes are tested separately. Call `prepare_static_world` at level load or after a batch of static changes, not during gameplay if avoidable. Queries cannot use stale geometry after edits.
- Find the earliest sweep impact and break equal-time ties by collider ID. Move to the contact with a small separation margin, apply restitution and Coulomb-style tangential friction, and resolve the unspent fraction of the step. Depenetrate initial overlaps and suppress tiny resting bounces. After eight impacts, halt movement if another impact remains and report the cap; impossible placements still require correction by the caller.
- `step_observed` supplies stable body/contact ordering, collider IDs, local substep time, contact point, normal and incoming normal speed. The replay claim is same build and host, not cross-platform lockstep.
- The sphere solver is for position in metres, bounded to ±100,000 per axis, and 0.001–100 m radii. Legacy default gravity points +Y; games importing Y-up geometry set gravity explicitly. This solver has no angular dynamics, rolling friction, solver islands, sleeping, moving platforms, dynamic pair contacts, articulations, or tyre model. It is not a full game engine physics qualification.

## Verification
Run `deliver --spec deliver-rugid-physics.toml --strict` with the pinned toolchain and dependencies. For timing, run the release example separately on an idle host; record model, build profile, workload, p50/p95/p99/max and contacts/cap counts. The gate checks replay and physical invariants, not a time threshold on a shared cloud host.

The cooked doorway gate uses the same 120 m/s sphere and source-free Vault asset with the panel on and off. The stress benchmark uses isolated lanes: it exercises many simultaneous contacts with static surfaces but does not exercise interactions among the actors. Counter “narrow_tests” counts candidate body/shape visits, not individual predicates inside the narrow phase.

## Next gate
Add dynamic contact manifolds with deterministic symmetric impulses, friction and angular inertia. Qualify a two-body crossing, a mixed static/dynamic corner, resting stacks, moving barriers and an articulated wheel/body rig, then use identical-input tuned/untuned runs to show a measurable change in contact forces and trajectory. No console or title readiness claim until tested in-game on target hardware.

## Reference result
AMD EPYC 9V74 shared Linux host, rustc 1.100.1, optimized headless build. Two 14,400-tick runs simulated 120 s each with 128 radius-0.25 m spheres, 1,280 AABBs and one plane. Each run recorded 1,833,485 contacts with no lane or floor violations, invalid bodies, or capped steps. Registration order was reversed on the second run; the full same-host replay digest matched. Steady-step p99 was 0.129–0.166 ms across the two runs; maxima were 2.472 and 10.694 ms. The latter exceeded a 120 Hz interval (8.33 ms), so this is not an every-frame deadline guarantee. Index build took 0.322–0.739 ms separately. These timings exclude render, audio, AI, game code and telemetry hashing/invariant checks.

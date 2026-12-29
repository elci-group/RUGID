# RUGID-PHYSICS-001 first review
Base: `gameplay/qualified-physics` at
`5a7faf9177e2d16d4ac939a8a319b9a186e04547`;
parent handoff base `1660da7d0d5ac620ec0935bebbb79aae9e6db97a`.

Use `sh tools/qualify-physics-consolidation.sh` from the patched tree.
The runner exercises the original headless targets, the standalone
experiments, and the opt-in combined path. The example's final line is
a versioned JSON trace (see the replay schema in this package). To run only
the trace: `cargo run --locked --no-default-features --example physics_consolidation`.

## Ownership / migration

- Use `WorldBuilder` at scene load. Load a valid cooked `Assembly` and
  register its static boxes once. Add only supported moving spheres/anchors
  and explicit planes; preserving rest/velocity units is the adapter's job.
  No moving mesh is admitted by this interface. Asset box coefficients use
  the sphere's authored coefficient under a neutral rigid surface law.
- `runtime::ConsolidatedRuntime` is an opt-in headless path, not a change
  to the default `Runtime::tick` or an RDF scene converter. It admits a
  fixed 60 Hz clock from integer elapsed nanoseconds, at most four ticks
  per call. Unadmitted time is an error; after faults no automatic retry or
  input consumption occurs. Resume explicitly with debt retained. Read
  committed snapshots and process only returned contacts, once.
- Rigid candidate owns all sphere motion. Legacy `physics/gameplay.rs`
  supplies the sphere pair/plane response and remaining-time loop;
  `physics/system.rs` supplies read-only cooked BVH candidates. Do not
  call the legacy static integrator on these bodies. Legacy RDF registration
  in `runtime.rs` still calls the old presentation-driven static solver for
  legacy scenes; it must be migrated and verified before switching defaults.
- Spindle and glass have independent material advance entry points; surface
  contact and flexible turf have independent reaction/correction paths.
  Vehicle C/C++ ABI and experiments hold their own assemblies and sparse
  deltas. None write the opt-in world. Do not couple them until trial work,
  topology, collision and presentation can commit together.
- The candidate stages a clone and publishes only after collision succeeds.
  Body handles are scene-local with generation checks; slot reuse/restore
  is not supported. Box, plane and sphere IDs are typed namespaces. Stable
  chronological trace occurrence is the ordinal within a tick, not yet
  a persistent asset/feature identity. Snapshot holds exact f64 body states
  for this build; box query boundaries remain in the existing f32 adapter.
  Allocations are bounded by structural counts, not measured steady-state
  arenas. `ContactKind` gains `Static`; exhaustive downstream Rust matches
  need a corresponding arm. Remove the patch or use the existing legacy
  entry point to roll back; no legacy saves/assets are converted.

| Gate | First-review status |
| --- | --- |
| Q01 | Baseline 163 library + 13 integration; candidate preserves names and standalone controls. |
| Q02 | 36,000 exact steps at 24/30/60/120 presentation schedules and irregular timing with one 250 ms stall; pause, debt and one-shot command tests. Presentation schedules are synthetic, not measured renderer FPS. |
| Q03 | Two impacts, thin cooked box, wall disabled, mirror and registration permutation; exact-energy analytical check and trace. |
| Q04 | Partial: thin-wall, glancing miss and one resting plane tested. Simultaneous island grouping/manifold convergence and stacks are not qualified; current loop serialises hits and is not a general solver. |
| Q05 | Indexed versus exhaustive candidate oracles: 1,000 seeds each for sphere sweep and static box BVH. No proof across arbitrary shapes. |
| Q06 | Partial: post-contact prepublish injection, stale generation and scan-budget rollback tested. Material and topology failure injection unrun. |
| Q07–Q09 | Unrun in the combined world. Standalone controls are compatibility only. |
| Q10 | Partial: canonical ordered state/contact replay and registration permutation verified headlessly; camera, live renderer and parallel worker equivalence unrun. |
| Q11 | Unrun: save/restore and handle reuse absent. |
| Q12 | Unrun: no TEEF/LMA27 adapter replay, mounted assets, PS4 execution, memory or FPS result. |

Next release blockers are simultaneous contact groups with an explicit
convergence budget, complete typed command/asset logs and RDF runtime
migration before enabling staged TexMat, glass or Spindle responses.

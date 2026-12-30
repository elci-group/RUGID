# RUGID Antix 0.1 — bounded agent move estimation

## Purpose and authority
Antix predicts possible Rp outcomes under *ceteris paribus*: from the accepted Intimation state, freeze the agent's currently observed environment and roll forward a candidate intent with the same gameplay movement resolver. Antix can recommend an intent, not move the live body, mutate terrain, write accepted Kr, or bypass contact/hinge/balance checks. When an agent acts, the real solver resolves actual physical state. An estimate remains conditional, not a guarantee or a calibrated probability.

## Native integration
The entry point `antix-course.cpp` uses the existing native 0.13 BalanceWalker/SensorWalker: genuine per-rig profiles, soles, source knee hinge, accepted poses, sensory fusion, turning and balance. The visible course is a fictional two-route height-field fixture. Both alternatives use the same forward lattice and native step sequence; neither contains authored animation. Candidate goals at either side are authored test affordances, not hardcoded foot movement. Each branch copies the accepted locomotor (gait including planted contact state, fusion, turn, controller state); its floor and geometry query is scoped to a **copy of observed world** using a reversible serial QueryScope. Route selection uses the observed state, not the true hidden fixture. Actual accepted motion uses the ordinary physical field and live obstacle clearance. Neither projection calls drawing nor updates accepted state. The static source geometry and lazily loaded immutable shoe/rig caches are shared; this adapter is deliberately serial, not thread-safe.

`antix.hpp` provides a generic evaluator, strict per-branch horizon and total tick budget, stable ordering/tie break, explicit feasible/blocked/horizon/unknown results and observation-version validity. The supplied test governor chooses only a feasible current-version estimate and prefers fewer predicted ticks, then the movement-effort proxy. Where no option qualifies during ordinary urgency, it holds for the test window instead of falsely claiming success. Urgent and disabled modes skip projection and defer to the pre-existing ordinary route controller. The 60Hz live solver is always the only movement authority. Effort is distance plus a dimensionally weighted speed-squared term, not calories or biological fatigue. The model reports sampled geometric and motor constraints, not medical, real-world safety or injury outcomes.

An environment cue increments observation version, invalidates previous recommendations and reruns estimates from current accepted body state. In the early cue test the alternative remains feasible and is selected; a later cue makes the candidate set unworkable and the agent holds. An actual terrain change with no cue does not leak into estimates; the live locomotor still responds to contact and rejects a bad prediction. Observation delivery in this demonstration is an authored fixture cue, **not** yet actual Retina optical visibility. The urgency Boolean is a governor input, **not** a complete Xhaust/Reaction integration.

## Evidence
11 native cases, all with original H09; 5,068 executed 60Hz ticks and 9,227 speculative 60Hz ticks across separate cases. 78,989,848 actual skinned vertex emissions; sampled character AABB vs central obstacle remained separated (minimum 0.687699m in completing cases). The serialized 24 numeric and integer movement fields in every executed tick match independent FNV-1a recomputation. Chosen forecast state fingerprints exactly match the realised trajectory in all stable completing cases, including the post-cue restart. Reversing candidate evaluation order is byte-exact, and unobserved world substitution preserves initial estimates byte-exact. Explicit insufficient horizon, both-blocked, late cue, urgency bypass, and disabled controls do not fabricate success. Seven malformed input guards pass. See qualification.json, unit.log and r*/ traces; verify.py recalculates checks from actual CSVs. This is not a cryptographic guarantee about the entire world state; the hash covers the listed actual movement state fields, not every internal variable.

| mode | fixture | observed decision |
|---|---|---|
|0|left step too abrupt|right, 804 ticks; exact|
|1|right step too abrupt|left, 819 ticks; exact|
|2|flat, both viable|right, 804 vs 819 ticks|
|3|Antix disabled|left fallback blocked at 197|
|4|early observed cue at tick 15|right→left, 816 total; post-cue 801 exact|
|5|urgent|no speculative ticks; legacy fallback blocked|
|6|40-tick horizon|unknown, hold|
|7|late cue at tick 70|initial right, then both blocked, hold|
|8|both options blocked|hold from start|
|9|reverse evaluation order|identical to mode0|
|10|unobserved actual terrain mismatch|false projection, live constraint blocks at 197|

## Reproduce
Use preceding 0.13 Movement source and unchanged 0.12/0.10/renderer dependencies, original rig banks and native TexMat bank. See dependency-pins.sha256, inherited from the prior verified course rather than bundling licensed rig banks. From this directory `./build.sh`, then source existing 0.10 env.sh (or set TEEF_HUMAN_BANK, TEEF_TEXMAT=1 and TEEF_TEXMAT_BANK). Run each case in its own directory, e.g. `../antix-course 0 8`, optional render parameter; `python verify.py` after collecting r0..r10. Native capture runs render actual pose through historic CPU Frame and Luminar; no new projection rendering or external animation. `g++ -std=c++17 -O2 unit.cpp -o unit && ./unit` exercises budget, stable tie break, validity, urgent and invalid inputs.
 
## Production gates
- This is a native **opt-in scoped integration** in the established movement proof, not a deployed Teef/full RUGID build, and not PS4-qualified. No Git push is implied.
- General jump, climbing, tool and dynamic-object adapters are not implemented. They must use real resolver operations and source-bound contact constraints, never invent successful futures.
- No external or future ground-truth oracle. Replace authored observation updates with actual per-agent Retina snapshots and confidence; include partial observability, uncertain support, moving objects and snapshot expiry. Revalidate at actuation; carry reasons, uncertainty bounds and version stamps.
- Introduce resumable simulation budgets and per-agent scheduling with Reaction/Xhaust, bounded cancellation, cache keys containing schema, observation and body state, telemetry for prediction error and elapsed CPU/memory. Current evaluator bounds *simulated ticks*, not wall-clock latency. To parallelize, remove mutable callback slots and make fork-local query ownership and renderer caches concurrency-safe; test replay across scheduling orders. Do not enable by default until integrated full-title stress, baseline exactness, native hardware budgets, and independent visual/physics qualification pass.

# RUGID Movement Intimation 0.8.1 — functional sensorimotor feedback
Opt-in ordinary walking native host candidate. Not deployed in full title or qualified on PS4.

## What actually runs
SensorWalker is the new transactional entrypoint. It observes accepted original-rig state in head, trunk, both shoulder/elbow/wrist chains, hip/knee/ankle chains and both soles (16 broad functional regions). It estimates head/trunk angle and rate, joint motion, currently loaded sole contact distribution, intent and the difference between a feasible forward-motion command prediction and accepted translation. Predicted terrain and observed future foothold remain separate. Unknown/stale samples have zero confidence and are not filled from hidden terrain. Hand-object contact, optional finger and jaw states are not claimed. Exact pinned source joint constraints and geometry remain authoritative.

The shared functional catalogue is pinned in channel-binding.json. 27 stable IDs are exported with typed value/rate, known, confidence, age (seconds); 19 are populated where relevant, eight optional hand/jaw states deliberately unknown. Additional vision.observed_terrain explicitly distinguishes observed and forecast surfaces. Public anatomical semantic IDs .L = source positive-X lane 1, .R = source negative-X lane 0, bound to THUM slot groups and CMU donor convention; internal gait lane names unchanged. Not biological nerve geometry. Head/wrist sample proxies derive from accepted source-length pose; near-rig knee points independently checked against actual native solved endpoints.

## How signals regulate motion
Visual/forecast mismatch starts evidence filtering, confidence-sensitive deadband/hysteresis and minimum observation delay. Unavailable or stale observation cannot produce an automatic sideways correction. Joint movement/rate, plantar support, orientation-rate and motor prediction coherence provide different phase-weighted adjustment confidence and budgets; time-to-contact and reach remain authoritative. Late events defer for subsequent planning. Small independent head stabilization uses observed head/trunk orientation. New state commits only after all three source display LODs accept. No tissue or anatomical force simulation.

## Qualification
10 original rigs × 4 benign surfaces × 3 displayed LODs × 240 ticks = 28,800 actual native poses. 16 broad regions sampled per tick; 14,549,760 actual source sole vertices. Forward knee, original segment length, and vertical bodyweight support retained. No sampled penetration beyond 10 micrometres, no posterior knee, no rejected benign fixture. Near-rig accepted knee estimate vs actual native solved point within 1.1 micrometres. Maximum illustrative head correction ~0.0082 rad (0.47 degrees).

Ten deterministic scenarios on original Dev:
- No surprise or alternating ±9 mm observation noise: no automatic shift. Noise can briefly cross detection threshold but never matures into motor action.
- Known ridge: voluntary placement, not surprise correction.
- Unexpected ~20.03 mm mismatch: early fused correction 13.04 mm; timer ready at tick 21 after detection tick 11, feasible correction begins tick 25. Late trial no current-step correction, explicit deferral.
- Missing or >200 ms stale observation: no automatic shift, hard ground constraints still on.
- Omitting joint feedback reduces the otherwise identical movement to 10.05 mm, plantar to 9.73 mm, head orientation to 12.06 mm. Actual correction authority depends on each signal.
- Optimized/UBSan scenario logs exact. 300 accepted steps and 8,400 named packets duplicate exact; malformed age/noise/tick and invalid confidence rejected. Nine malformed native queries reject transactionally and restored valid input resumes exactly.
- Previous controller, 24,000 old headless states, native 0.7 knee-path baseline and 20 nonwalking RGB/depth cases exact if new path is not chosen.

## Native capture
12 seconds silent native 1280×720/24fps, half-speed actual Dev. Three terrain scenes: expected/voluntary, observed surprise, and surprise with observation unavailable. Right bars show actual functional channel availability/reliability, not measured nerve impulses. Peak evidence and offset below. 20,989,397 native human TexMat samples; 2,304 displayed channel samples.

## Limitations
No full head-to-toe neural anatomy mesh, action potentials, real nerve activation, physiological conduction, clinical calibration, finger sensing, hand contact or jaw tracking. Terrain observation is caller-provided paired height samples, not computer vision; physical hard support remains authoritative. Bodyweight and pressure proxy are quasi-static, not measured dynamic forces. No moving ground, hard terrain, stairs, full joint/turning revision, live title, GPU or PS4 qualification. See REFERENCES-08.md.

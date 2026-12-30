# RUGID / Reaction Hazard Awareness 0.1
Native opt-in observation scheduling for fictional gameplay stimuli. It changes when an agent samples a known source, not the 60Hz physics tick, render schedule, or player-object visibility. Severity and sensory magnitude are normalized game telemetry, not physical risk probabilities or real-world danger advice.

## Architecture
1. A source enters only via an explicitly delivered observable cue. The source-owned callback supplies current visible synthetic packets only when scheduled; it can return no observation.
2. Track stores the last observed world position, severity, sensory magnitude, context and timestamp. Observer proximity combines present agent location and last observed source location, never a hidden transform. A changed unseen source cannot change urgency until actual observation.
3. Urgency combines severity (.62), proximity (.27), sensory magnitude (.08) and novelty (.03). Proximity = 1/(1+(distance/3)^2). Stable observations habituate the magnitude/novelty contribution, not severity. Default interval 10–120 60Hz ticks; validated Policy exposes interval bounds, freshness, lost-signal retry, near-distance scale and weights. Freshness must exceed the maximum overload attempt-gap bound.
4. New cues request immediate rechecks, subject to the hard budget (two source callbacks/tick by default). Absolute recheck deadlines outrank event/soft urgency; oldest pending event, urgency plus lateness, then stable ID break ties. Maximum admitted-source attempt gap = maxCheckTicks + ceil(8/budget)-1 ticks. This budgets calls, not wall time, and assumes the synchronous callback returns normally.
5. A miss marks cached evidence occluded and ages confidence; it does not certify safety. After 180 ticks by default the evidence becomes UNKNOWN, severity and magnitude unavailable, without stale authority. The previously tracked identity can be reacquired by bounded retry.
6. Reaction consumes only actual fresh sample packets plus age-bounded retained risk, never replays the cached risk as a new stimulus. Reaction focus and skeletal head response remain distinct from requesting source inspections; peripheral or auditory checks need not turn the head. Engaged physical tasks retain their safe game-defined release boundary instead of dropping a prop due to a perception timeout.

## Native integration
Enable RUGID_HAZARD_AWARENESS=1 in Bay03's H09 native skinned rig, contact controller, fixed 60Hz world, TexMat and Luminar renderer. The previous eager adapter remains the default when opt-out. The scheduler adapter is fictional ranged source sensing (4m) and a source-specific intentional blackout, not actual geometric Retina line-of-sight or a full-title qualification. The blackout test blocks the field source from ticks300–649; the same visible field panel and world remain rendered independently. No real rescue, injury, weapon, PS4 or full Teef integration claim.

## Actual fixed-duration measurements
Two stable 60-second windows ran 7200 ticks on eight discovered synthetic sources with a budget of two callbacks/tick. First-minute measured observation counts:
- Equal magnitude and severity, near 1m 75 vs far 12m 50.
- Equal range and magnitude, high severity .90 82 vs low .20 40.
- Distant significant 15m/.96 76 vs nearby insignificant 1m/.09 42.
- Equal range/severity, high magnitude .95 56 vs low .15 51.
- Same source, initially far/minor 14m/.12 then nearer/significant 1m/.92: 34 then 142 checks in consecutive 60-second windows.
- Second-minute counts 72,48,38,78,42,74,51,54: familiar high-magnitude source 56→54 as habituation reaches1.0; severity remains.
- Hidden source changes at25: no effect before cue-triggered query70, urgency .205468→.938. Observer motion alone accelerates due75→57 ticks using remembered anchor.
- Lost signal held then explicitly expired, reacquired through fresh cue. Undiscovered sources queried zero times.
- Overload: eight sources, one callback/tick, sustained cue flood and recurring bursts. Worst actual recheck gap120 ticks=2.00s vs bound127=2.117s; max cue latency7 ticks=0.117s; deterministic input order reversal and no starvation.
- Config test: 4–60 ticks interval, 100 tick freshness, 153 actual checks/minute for near source, hard gap bound63. Invalid too-short freshness rejected.

## Native qualification
Previous opt-out SHA256 00f2ade04a87776e3356246d56a9ae7e61c54c31eb490083ccf625dfc02e6aa7 is exact.
Enabled and reversed-input traces/awareness telemetry exactly identical. Native legacy/normal/masked each advance1645 world ticks and match prop positions, action phases, contact witnesses, gate and clearance states. Active sensing invokes140 callbacks vs7156 source packet sets emitted by the previous eager fixture (98% fewer source observations, NOT a CPU/GPU speedup measurement).
Deliberately masked native field expires at458 (age180), remains UNKNOWN through649, reacquires immediately650; decision score -1 while unknown. Native head coordinates and Reaction focus are measured. The 720p/24fps preview uses one actual render frame per four 60Hz ticks, then a labelled measured-count summary; overlay labels derive from trace. No player visual culling triggered by scheduler.
Source includes local changes and pinned dependencies; full RUGID/Teef source and human banks are not duplicated.

## Reproduce the code
Run g++ -std=c++17 -O2 test.cpp -o test && ./test, then ./build.sh. Source the existing native environment at /tmp/rugid-movement-v010-astra/env.sh.
Run line in subfolders: legacy mode0 with env off; active mode0 with RUGID_HAZARD_AWARENESS=1; reordered mode5 with same env; occluded and policy-check mode0 with env on and HAZ_OCCLUDE_SOURCE=3. Redirect stdout to qa.log, stderr to err.log. Run verify-native.py from this root.
For native capture repeat occluded with media argument from capture subfolder, compare capture against trace and run overlay.py. The source captures are 720p24 at 4 ticks/frame; encode with FFmpeg tpad clone tail duration6.5 seconds, dark end-card background, subtitles=awareness.ass, H.264.

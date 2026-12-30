# RUGID Movement Intimation — escalating game-risk course 0.1
**Isolated native 0.13 host test.** Same original Teef actor, same destination (0, 27.2 m), same four fork modules and seed, three policies. Each fork has a short exposed route around a solid divider and a longer protected bypass around the divider and an additional solid barrier. Exact routes are solved by a spatial lattice from the actual current root, physical obstacles and permitted branch at the midpoint. The controller chooses whichever generated route has the lower policy cost; no timed playback or fixed branch sequence. Its accepted locomotion states are drawn by the original source-character renderer.

## Artificial risk and consequences
These values are fictional game-design parameters, NOT probabilities of real injury or death. Each selected exposed lane executes one deterministic seeded draw when the actual root crosses that fork's midpoint. The protected lanes have zero configured game hazard in this test. Both branches still require native physical clearance of solid objects.

| Stage | Delay | Mobility penalty (injury abstraction) | Attempt loss (fatality abstraction) | Any adverse game event |
|---|---:|---:|---:|---:|
| 1 | 14% | 3% | 1% | 18% |
| 2 | 20% | 8% | 2.5% | 30.5% |
| 3 | 28% | 13% | 5.5% | 46.5% |
| 4 | 30% | 22% | 12% | 64% |

Exclusive categories: clean, delay, mobility, loss. Delay asks the native walker to brake and hold for 132 simulation ticks (2.2 s); the mobility penalty caps requested speed at 0.32 m/s for 180 ticks (3 s). Loss marks the run ended, zeroes desired movement permanently and allows ordinary deceleration to settle. No wounds, physical impacts, tissue simulation or injury causation are implemented or depicted. No character is instantly teleported or respawned. No real-life safety or medical assumption is intended.

## Decision logic
Both branches generate feasible root paths from the current root to the next checkpoint. Estimated traversal cost = generated path length / nominal commanded branch speed (protected .64 m/s, exposed .88 m/s). Weighted expected loss = profile lossWeight × [P(delay) × 2.2 seconds + P(mobility) × 3 seconds × (1 − .32/.88) + P(loss) × resetCost]. resetCost is an abstract configured equivalent-seconds penalty 18, 26, 34, 42 across stages, NOT actual measured respawn duration. This design uses stage-local expected utility, not a global optimal/retry solver. Cost is expressed in equivalent seconds and is not predicted stopwatch time. Loss weights: cautious 10, balanced 2.2, risk-seeking .22. The protected lane cost excludes any artificial risk. Choice is recalculated from current root at each stage, including physical feasibility, not preselected by profile.

## Verified test witness (seed 396)
Seed 396 is explicitly selected by test search to exercise delay, mobility and terminal loss categories, not representative of a randomly selected course run. The exact seeded draws are independent of policy and shared across all tests; protected-route risk is zero. probability.csv additionally samples 100,000 distinct fixed seeds per stage (100,000..199,999, not seed 396). Counts are close to all configured per-stage probabilities (each within 0.6 percentage points).

| Policy | Stages selected | Measured completion/loss time | Result |
|---|---|---:|---|
| Cautious | protected, protected, protected, protected | 62.117s | Finished |
| Balanced | exposed, exposed, protected, protected | 56.267s | Finished after delay |
| Risk-seeking | exposed, exposed, exposed, exposed | 40.683s to loss | Delay, mobility penalty, attempt lost at stage 4 |

Example balanced stage 2 protected vs exposed policy cost 13.17 vs 11.21 equivalent sec. Stage 3 flips to 13.16 vs 14.49. The risk-seeking policy still chooses exposed stage 4 (9.82 vs 13.15 equivalent seconds). Actual chosen branches and actual midpoint crossings are verified separately in the trace. Cautious traveled 33.40 m, balanced 31.83 m, risk-seeking 25.72 m including post-loss deceleration. Last is not a winning time. The native motion test includes 2s after completion or loss to permit physical braking; quoted finish/loss times exclude that settling.

Time-loss state lasts exactly 132 ticks; after native deceleration the actor's median speed during it is zero. Mobility state lasts exactly 180 ticks; actual median root speed 0.30265 m/s and peak after first 0.5s 0.31429 m/s (speed transitions take time; the controller receives an immediate cap but does not teleport). Loss results in approximately .144 m of normal deceleration after the declared termination, with no later gate entered.

## Native checks
- 9,910 accepted native 60Hz ticks, 154,457,260 original near-LOD emitted vertex samples across three independent runs of the same source character. All accepted states qualify all three LOD ground/hinge constraints through existing BalanceWalker; actual full near-LOD skin path audited each tick. No rejected native pose, no obstacle AABB overlap. Minimum horizontal whole-body mesh separation from solids: 0.4461m, 0.0444m, 0.6169m for cautious, balanced, risk-seeking respectively. This is conservative per-tick horizontal AABB disjointness, not continuous collision or guarantee against body self-contact.
- Exact zero planted-anchor slip in all observed accepted states; source segment-length errors below 0.42µm; no negative observed sole floor gap. Native terrain motion not supplied by an authored animation clip.
- Actual near-LOD native render and headless run produce identical six full CSV files, including per-tick roots and chosen paths/gates/outcomes. Reproduction hashes retained.
- 400,000 deterministic PRNG draws across four stage distributions: any failure rises 18.0%, 30.5%, 46.5%, 64.0% configured. All bins sampled; event-engine tests verify duplicate/terminal admission and exact command penalty length. The per-stage rates are not calibrated to empirical risk or exposure.

## Delivered native video
31.667s, 760 frames, 1280×720, 24 fps, silent H.264. Three native source-character replay excerpts taken from 60Hz runtime at 12 samples/sec and displayed at 24 fps (labelled 2×). Explicit editorial cuts avoid long uneventful travel; actual full-rate traces and timestamps remain available. Native TexMat source material samples and Luminar floor-shadow receiver data recorded in the media logs. Captions derive from recorded frame metadata, event state and policy costs; no animated stock footage or predicted movement. Map white point = actual root; mint line = remaining generated plan. Stage risk is a level-design hazard label; loss is a game-scoring state and is shown as a stopped character, not an injury animation.

## Reproduction
Requires existing native RUGID 0.13 obstacle runtime and 0.12/0.10 overlay/support dependencies (dependency-pins.sha256), original source human and TexMat banks, g++17, ffmpeg, Python 3. No third-party meshes or original assets duplicated. In fresh working folder:

    ./build.sh
    . /tmp/rugid-movement-v010-astra/env.sh
    ./risk-course probability
    for i in 0 1 2; do ./risk-course "$i" 8 396; done
    # Bundled capture windows affect output recording only:
    for i in 0 1 2; do ./risk-course "$i" 8 396 media; done
    sha256sum -c replay-before.sha256
    python3 analyze.py
    python3 overlay.py
    ./combine.sh

This is a native host fixture, not a whole game. No live-title integration, PS4 qualification, actual physical hazardous surfaces, real-world safety validation, biomechanical injury simulation, probabilistic inference about people or claim of natural human movement.

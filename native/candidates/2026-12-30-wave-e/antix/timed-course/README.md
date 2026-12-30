# Antix timed arcade obstacle course
A nonviolent game-control analogue to a timed run-and-act course: one source H09 native character must cross a 6.2m corridor populated with two solid block obstacles, two mild ramp profiles and four progress-released virtual control checkpoints. Each digital display shows a moving cursor and a green time band. Clear a token by completing the ordinary native hand-controller presentation/dwell inside that band. No weapon, aiming, projectile, hit, target body, opponent or real-world combat logic. Decorative floating displays do not influence physics or targeting. Task completion requires all four tokens plus reaching the finish. The native BalanceWalker is still a walking solver, measured peak .94m/s; this test does not demonstrate a running gait.

All policies use the same physical body/actuators (shoulder, hand, curl, posture, gaze, ground support), same route and same clock. Antix uses the existing adaptive review cadence and transactional state forks from the original 0.4/0.5 native path. At an eligible review, project candidate start delays in a bounded 90-tick horizon; select earliest start with verified token acceptance, forecast conditional rejection too. Forecasts never mutate live state. On result, observed revision advances; next review resolves actual consequence. No global optimality proof, no guarantee of wall-clock real-time work: the candidate search is synchronous, not the newer multi-agent 0.8 broker. No real Retina integration or visual comprehension: phase is a published virtual game clock. No external code or asset replacement. No game-title integration.

## Results
| Mode | Time | Tokens | Attempts | Rejected / missed |
| --- | ---: | ---: | ---: | ---: |
| Antix concurrent | 12.633s | 4 | 4 | 0 / 0 |
| Antix sequential | 21.817s | 4 | 4 | 0 / 0 |
| Reactive concurrent | 40s DNF | 3 | 22 | 0 / 18 (+1 active) |
| Concurrent first denial | 12.550s | 4 | 5 | 1 / 0 |

42.093% less completion time than the sequential control (one fixture). First denial changes accepted motion timing; its slightly faster result is not evidence that denial helps generally. 307/307 active ticks are concurrent with progress >0.2m/s; sequential 90/216 due to existing momentum, not instantaneous stop. 5,220 native 60Hz ticks; 61,595 speculative ticks (23,897+10,779+26,919; 13 selected acknowledgement fingerprints), 81,358,920 source-vertex emissions, zero rejected physical steps, min sampled geometry AABB separation .633546m. Independent verifier checks exact clock release, result/accounting, acceptance windows, actual per-tick gait hash proofs, and finish. Four selected baseline acceptance states, four sequential, five denial run states match exactly. Reactive starts when current window is green and lacks forecast, so misses are fixture-specific. No claim about actual human cognition, global best timing, or combat.

720p footage is the native historical RUGID Frame CPU path, 303 unique temporal samples at 24fps, Luminar/TexMat active; no audio. It is the arcade fixture, not Call of Duty footage, a gunfight or sprint. Replayed baseline trace and forecasts byte-exact with rendering enabled.

## Reproduction
Use original archived 0.4/0.5 BalanceWalker and human render headers, source human bank, TexMat bank and historical renderer. Path pins in dependency.sha256 and build.sh. Source fixture, prior native adapter wrapper, cadence, test harness, independent verifier and result traces included. Run ./build.sh, source the existing engine env.sh, run course mode 0..3 with actor 8 from r0..r3 (mode2 intentionally returns 3 for timeout), then python verify.py. Optional third argument renders media. This is a staged candidate only, no PS4/full-title/GPU performance claim.

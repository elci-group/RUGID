# RUGID Antix 0.5 — fictional concurrent arcade pressure test

This is a deliberately nonviolent abstraction of a one-versus-four "run and act" survival challenge. It does not model guns, physical combat, aiming, opponents' positions, projectiles, cover, tactics, injury or ammunition. Four independent arcade timer streams raise a single game pressure score. One native source H09 agent must traverse the neutral route to the exit before a pressure score of 22. It owns six abstract game credits, each acknowledged action subtracting 9 points (floor 0). Score timing, credit effects and the loss condition are fictional game rules, not human safety measures. A signal can be rejected as a test outcome, without producing an actual weapon effect.

## Native concurrency and Antix
The live actor uses the prior Antix 0.4 transactional BalanceWalker, native hand/arm actuators, posture, gaze and physical ground support. Only the actual accepted movement changes live state. A credit is expended when signal action begins; acknowledgement happens only after the accepted right-hand presentation/curl motor goal has accumulated the required dwell. Simultaneous mode continues locomotion throughout that action. Sequential control requests no travel while the action is active; momentum can continue briefly, and the actor must subsequently accelerate again. The scene is a neutral obstacle course rather than a combat layout.

At each eligible 0.2 adaptive review, Antix forks the current complete movement/arena state and evaluates up to 90 simulated ticks for each of three alternatives: wait, signal accepted, signal denied. Each trial uses a local frozen query and the same native solver; accepted/denied are purely conditional scoreboard results. The choice uses anticipated score pressure and credit consumption, not target geometry. A prediction that fails to resolve produces no acknowledgement. Results are logged as expected relative tick, pressure and native full motor-state fingerprint; independently compared to the actual observed acknowledgement. A denied first result in mode 3 is deliberately not known to Antix in advance; the denied hypothesis is evaluated alongside success. After the true signal result arrives, observation revision advances and ordinary 0.2 cadence reassesses. There is no modeled tactical attack or target. Other source timers continue independently.

## Qualification
Five native cases, 3,855 executed 60 Hz ticks, 12,417 speculative ticks, 60,084,030 actual source-vertex emissions. 17 selected action acknowledgements exactly match the relevant conditional forecast's body fingerprint, tick, and pressure. Independent score conservation, six-credit ledger, four independent source counters, movement/action overlap and positive sampled mesh separation passed. No native rejected poses.

| Case | Result | Time | Peak pressure | Used credits |
| --- | --- | --- | --- | --- |
| Concurrent Antix | Exit | 13.40 s | 13/22 | 5/6 |
| Sequential Antix | Game loss | 18.77 s | 22/22 | 6/6 |
| Movement only | Game loss | 5.27 s | 22/22 | 0/6 |
| Concurrent with first signal denied | Exit | 13.40 s | 19/22 | 6/6 |
| Reactive concurrent no forecasting | Exit | 13.42 s | 19/22 | 5/6 |

Concurrent Antix advanced above 0.2m/s on 288 of its 292 active signal ticks (98.63%). The denied-first case succeeded on the same 804-tick schedule and used all six credits, with one rejection and five accepted actions. Reactive concurrent completed too; Antix's distinction was peak pressure 13 vs19 and more moving-action ticks, not that forecasting was absolutely necessary. This is evidence in one illustrative game fixture, not a general claim of superior agents or real-world survival.

## Reproduce
Build with ./build.sh using exact original 0.4 source fragments in base/ and prior native BASE,V12,V10,M,B dependencies. Source original 0.10 env.sh for existing authorized rig/TexMat banks. Run ../arcade MODE 8 in r0..r4 then python verify.py. Optional third parameter renders actual historic native 720p Frame output with Luminar/TexMat and a scoreboard overlay. No rig/model or prior native user assets redistributed. Media is synthetic arcade gameplay, not a gunfight recording.

## Limits
Native shadow forecasts are serial and horizon-bounded, not proof of simultaneous OS-thread scheduling or guaranteed real-time performance. This is an isolated candidate using explicit game timer observations, not production Teef, real Retina, general hand-object contact, full-title deployment, GPU, or PS4 qualification. No weapon mechanics or harm optimization included. 

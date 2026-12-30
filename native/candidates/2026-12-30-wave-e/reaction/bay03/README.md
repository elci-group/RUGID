# RUGID Reaction / Bay 03
Concurrent-risk native gameplay qualification. Bay 02's two prescribed manipulations are replaced by simultaneous observations, an interruptible physical task, a scarce shared resource, mutually exclusive relay allocations and external rescue windows. This is an original fictional puzzle fixture, not calibrated firefighting, injury, material-temperature physics, PPE or emergency training.

## What changes
- Two independent game fragments enter at ticks 36 and 1100. Each falls using 60 Hz gravity, bounces on the supported tray, is handled only after source hand contact, and moves onto a conveyor/hopper; no expiry-based removal. Abstract field and reserve alarms arrive concurrently at 119. The relay cassette is shared, not duplicated. A motorized supported staging rack transfers a waiting obstruction out of the manipulation envelope temporarily; it remains outstanding and does not count as cleared. The original parcel returns after the cassette is parked.
- Reaction's observed hazard salience/risk, context, and surprise vary at each step. The decision controller uses observed reported risk (not an inferred injury probability), a fictional countdown weighting, eligibility including availability of the cassette and physical object, a continuation bonus, and a change threshold. It evaluates currently known alternatives each tick. Only pre-grasp reach can rewind; once both hands latch, that action is completed to its release boundary even when a fresh cue temporarily has a higher risk score.
- A new source-hand-confirmed cassette transfer selects a physical slot. The one-use token is spent only after the cassette is placed at that slot. Alternative allocation can become impossible. Independent area integrity and reserve meters are scripted game numbers: unresolved alarms deplete separate point budgets after their declared deadlines. No claim that these map to danger/time thresholds in the real world. The field relay, both hopper catches, integrity above 25 points, a 45-tick clear interval, and a live external rescue offer must coincide. An external offer expires if requirements are not met. External availability is a supplied scenario event, not permission fabricated by the agent.
- The initial reach in base and counterfactual is identical. Changing the relative urgency and announced deadline of the field cue at tick 119 changes prioritization and the outcome. This explicitly exposes the bounded policy's failure under an under-prioritized essential prerequisite; it is not an optimal global planner, and it does not know future external events.
- Native source character H09 is skinned on the existing linked 43-segment rig. Bay 02's fictional protective workwear is retained. No canned animation clip drives the source hands; an authored bounded parcel reach/placement envelope is resolved into source-limb targets. Contact is tested over emitted LOD0 hand vertices. The source-body and prop extents are independently sampled each tick; no continuous collision, whole-building or finger friction solver claimed.
- Industrial hall uses native TexMat and Luminar mesh-light receiver. Key/rack geometry, changing panel lamps, additional trays, moving mechanisms and lift are native game scene objects. The videos are actual offscreen host render; 1280×720/24fps, one capture frame per four 60 Hz simulation steps (1.6×). HUD and synthetic event sonification are added from traces, and are explicitly not live visual perception or medical readouts.
- No native PS4 validation, Teef integration, or actual extraction walk onto the lift; result measures access to docked lift.

## Test variants
0 base: field selected before grip after aborting first reach; reserve cue rises while hand latch is committed, then the shared token is consumed by field. Two fragments clear, second rescue offer accepted.
1 changed field cue at tick119: first fragment transferred before relay; chooses reserve instead of field; exhausts cassette, clears both debris, cannot obtain rescue. Final integrity 40.72 game points; prioritisation is locally plausible but globally loses.
2 zero available cassettes: both fragments move, no artificial field activation, no rescue.
3 external rescue never offered: field and both fragments completed, no lift.
4 grasp witness denied: physically posed hands approach, but no latch/motion commits, no rescue.
5 reversed incoming packet order: base trace byte-identical.
6 immediately stronger reserve cue: reserve allocation selected first instead, field unavailable, rescue fails.
The independent verifier checks all seven results, physical movement bounds and contacts while constrained, identical early prefix, packet permutation determinism, actual preemption/deferral, and gate predicates. Source-body vertices >4mm inside any Deck/Clamped prop and prop-prop extents overlapping >0.1mm were zero across every final run. This is sampled proxy QA, not universal CCD.

## Reproduce
Requires existing RUGID host v0.13/v0.12 renderer, H09/ten original human bank files and native TexMat dependencies listed in dependency pins. The source package includes local source changes and traces but does not duplicate the complete project or licensed asset bank. 
```sh
./build.sh
. /tmp/rugid-movement-v010-astra/env.sh
for mode in 0 1 2 3 4 5 6; do ./line "$mode"; done
python3 verify.py
for mode in 0 1; do
 mkdir -p "capture$mode"; (cd "capture$mode" && ../line "$mode" media)
 python3 hud.py "$mode"
 python3 audio.py "$mode"
 ffmpeg -i "capture$mode/native.mp4" -i "bay-$mode.wav" -vf "subtitles=hud-$mode.ass" -c:v libx264 -crf 20 -c:a aac -b:a 80k -movflags +faststart "bay-$mode.mp4"
done
```
No actual injury, flame spread or fire risk predictions are included.

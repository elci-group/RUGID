# RUGID 0.12 | Coherent joints in the parcel task
**Native host candidate.** This corrects an observable elbow reversal in the stationary bench task, not the whole game's movement system. No source character geometry, source weights, finger chains, texture pages, parcel or bench dimensions were replaced. Rendering is the actual CPU Teef/RUGID draw path. Neither PS4 nor a live Teef title was run.

### What broke
The 0.11 wrist destination was valid and both arm segment lengths were right, but the point selecting the elbow's side approached the shoulder-to-wrist line. Its projection nearly vanished and could reappear on the opposite side. The old renderer separately rotated both long bones from their bind pose and started rotating the palm to a world-space parcel orientation before the hand arrived. A valid wrist destination therefore did not imply a coherent arm.

### What changed
The task carries the idle arm's plane normal to the new reach axis, blends it with a signed character-frame normal, and constructs a perpendicular bend direction with nondegeneracy checks. Two-link IK still respects each source segment length. On display, the upper arm's source bend plane follows the solved hinge; the forearm inherits the hinge and owns longitudinal roll. The hand inherits that roll and swings relative to the forearm, arriving at the original LOD-specific surface grasp. Instead of simply clamping the wrist, the hand follows a revised approach above the table, with a smaller outward excursion and less shoulder advance. Head pitch retains a small share of the revised trunk attitude. No task durations were lengthened. The former work path is retained behind the station's coherent=false switch. Ordinary walking is outside that opt-in branch.

### What the actual characters did
10 original rigs × two mirrored station arrangements (flat and gentle grade) × three actual native levels of detail × 480 ticks produced 28,800 accepted full-body poses, or 57,600 arms. Maxima below are across all samples; they can occur on different rigs. Per-metric min/max, rig, LOD, mirror, side and tick witnesses are in qualification.json.

| Displayed quantity | 0.11 | 0.12 |
| --- | ---: | ---: |
| Largest change in elbow-plane direction per 1/60 s | 122.91° | 2.65° |
| Largest forearm-to-hand bend | 136.31° | 45.85° |
| Maximum wrist rotation speed relative to forearm | 7,258.43°/s | 91.45°/s |
| Maximum mismatch between upper arm's source hinge axis and actual elbow plane normal | 179.94° | <0.001° |
| Maximum outer elbow offset beyond its shoulder | 26.89 cm | 19.16 cm |
| Maximum upper-arm rotation per second in character space | 6,234.75°/s | 262.95°/s |
| Peak forward/lateral/local vertical axis stretch at sampled torso vertices | 1.479× | 1.250× |

Peak elbow flex was 129.11° → 126.70°. Keeping a bent elbow was deliberate; it is the abrupt changes in **direction**, not elbow bending itself, that were wrong. The revised source still has outboard elbows during parts of approach, open hands, one forearm segment for axial roll, and just one authored torso skin group. Held poses can look stiff and head/shoulder motion is approximate. Neither the joint axes nor these angular speeds are clinically calibrated.

### Contact and compatibility
- All 29,100 acquired hand-side contact witnesses within 9.66 µm of the box face; maximum original upper/forearm length error 0.239 µm. This is a geometric coincidence in this fixture, not biological skin precision.
- 217,042,560 displayed mesh-vertex samples; no tested >10 µm parcel or tabletop penetration. All seven solids (parcel, top, apron and four legs) tested against complete emitted source triangles each sampled 60-Hz pose. 2,250,924,480 broad candidates; 2,574 narrower SATs; zero interior crossings at a 20 µm inward margin. No claim of continuously swept or general self-collision.
- 14,549,760 shoe positions and 172,800 hip, knee and ankle endpoints bitwise unchanged. 11,572,560 sampled torso-weighted local Jacobians stayed finite and positive, revised minimum determinant .775; the extrema of tested coordinate-axis stretch were .792 to 1.250, not singular values or tissue strain.
- With coherent=false on 0.12 vs an independent frozen 0.11 compile: **600 identical emitted vertex/link snapshots**, including **40 identical rendered 720p RGB+depth frames**. Combined SHA-256: 8de67bbf0e7d0df45797d6b39d2e9c96fdf6698d01abaf3aa1642c7b8f8f5d08. 3,840 accepted replay pairs; 768 injected invalid events/poses and 96 malformed stations rejected. Separate translated/rotated and 0, 2, 8 kg fixture checks passed on 8,640 LOD samples. This is not a generalized load/strength result.
- Native capture: 16s, 1280×720, 24 fps, silent H.264, two original actors; 37,198,895 human material reads/samples reported by the renderer and 6,291,456 Luminar floor receiver rays. A separate 12.54s A/B editorial crop uses the old and revised native footage at matching times, including an explicitly marked quarter-speed replay. No animation AI, skeletal proxy or image generation.

### Human observation, not a performance target
The preceding work-video audit informed the task order (see preceding-reference-notes.md). For this revision we additionally measured the previously sourced publicly available [CMU Graphics Lab Motion Capture Database](https://mocap.cs.cmu.edu/) recordings 69_69, 69_73 and separate take 69_74. The first reference pose is excluded; handedness is kept separate. Sampling every second 120-Hz frame, for consecutive samples where elbow flexion is at least 25° on both frames, the largest plane change in each side/trial ranged from 1.94° to 4.51° per ~1/60 s. The tasks include walking and floor-level pickups, not this waist-high station; this is a descriptive continuity cross-check, not a tolerance fitted to the subjects or proof that our motion matches theirs. The hand-to-FingerBase offset is zero in these converted takes, so **no independently measured human wrist-bend magnitude** is claimed. The source data is not redistributed.

### Reproduction
Use the existing source-bank and native renderer identified in dependency-pins.sha256. This archive is an overlay for the existing 0.10/0.11 integration, not a standalone game. Copy its three patched/*.hpp files together (human-render.hpp includes its neighbouring headers). Keep 0.10's other patched headers and native sensory files in the include path. build.sh accepts PREV (0.10 root), RUGID_MERGED and RUGID_BASE overrides. Point TEEF_HUMAN_BANK and TEEF_TEXMAT_BANK at the original banks and set TEEF_TEXMAT=1. From the unpacked working folder:

    ./build.sh angles && ./angles 10 3 > angles-final.log
    ./build.sh native-qa
    for l in 0 1 2; do ./native-qa "$l" 10 1 sat > "qa-$l.log"; done
    ./build.sh verify-trunk && ./verify-trunk > trunk012.log
    ./build.sh guards && ./guards > guards.log
    ./build.sh rotated && ./rotated > rotated.log
    ./regress.sh                       # OLD=<frozen 0.11 root>, PREV=<0.10 root>
    ./build.sh capture012 && ./capture012
    ./review.sh /path/to/original-0.11.mp4 RUGID-Work-Motion-0.12.mp4
    python3 reference-arm.py /path/to/CMU/subject69 > reference-arm.json
    python3 verify.py                  # verifies bundled evidence and gates

To reproduce baseline angles, put angles.cpp beside the frozen 0.11 work-task.hpp, compile with that release's build.sh and run the same command (arguments 10 3). Original banks/draw headers have separate provenance; see input hashes. No personal data or raw motion footage is included.

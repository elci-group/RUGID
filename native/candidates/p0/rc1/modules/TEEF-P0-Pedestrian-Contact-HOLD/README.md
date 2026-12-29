# E20 fixed-tick visual pedestrian contact candidate (HOLD)
Opt-in `TEEF_WALK_CONTACT=1`. Default path unchanged for ambient rendering; no edits to base checkout or rig bank. New bounded contact state is embedded per ambient actor in the actual E20 Game::tick; the simulation retains ownership of the original actor positions. No player movement/foot gameplay physics or weapon/fighting behavior changes. Original E20 scene is Olympic Park candidate, not a verified present Hackney map.
 
Uses the existing ten THUMV003 textured people and their original segment lengths. LMA27 gait bank Compact Quiet style 22 Walk/Jog catalog stance duty .575/.414, stride 1.2998/1.8578m and ankle-target clearance .095/.166m are source-informed seed parameters; this is neither direct Rust sampler reuse nor motion capture. Stride phase integrates actual root distance; world-foot contact targets are held through stance. Short bounded velocity-predicted swing, smoothstep horizontal transfer, sine-squared clearance, bounded heading and speed blending. Stops permit a settling swing; actual per-rig shoe datum extracted from LOD0 geometry dominant-weighted to each foot segment, and pelvis height is adjusted only in pose to retain reach. Existing root, collision and movement speed not changed.
 
Native E20 renderer proof uses the real THUM mesh/texture rasterization and its Luminar flag, but the old E20 path lacks the cooked TexMat optical pages. Comparison uses native body draw and simple reference plane; not a cinematic full game scene. Actual game tick + actual ambient draw hook separately tested. Audit counts only sampled ankle pivot/vertices with >=200/255 sole-segment weights, not full shoe collision. Foot orientation derives from current yaw, not a six-DoF contact lock. Turn/reversal, full-body strain, foot penetration on all terrain/LOD, crowd moving optical shadow, streaming, controller player traversal, PS4, cross-platform replay and realistic full-body artistry remain unqualified. Neutral arms replace existing Tourist phone/reach flourish in this opt-in path; preserve behavior before promotion. This candidate must stay default-off.
 
## Reproduction on original E20 source tree
```sh
C=/tmp/teef-rider-fix/candidate
D=$(pwd)
mkdir stage
for f in "$C"/*.hpp "$C/rugid.o" "$C/assets"; do ln -s "$f" "stage/$(basename "$f")"; done
for f in ambient.hpp chase.hpp character_civilian.hpp ambient_render.hpp; do rm "stage/$f"; cp "$C/$f" "stage/$f"; (cd stage && patch --fuzz=0 "$f" < "$D/$f.patch"); done
cp locomotion.hpp probe.cpp stage/
cd stage
g++ -O1 -std=c++17 -pthread probe.cpp rugid.o -lz -o probe
TEEF_WALK_CONTACT=1 ./probe
TEEF_WALK_CONTACT=0 ./probe
```
The test stores 6 PPM files in /tmp/p0-motion; scene fixture renders same camera/THUM asset in baseline/candidate. Tested code emits actual geometry, not image simulation. Historical failed fixture had swapped bank side then long-swing IK error; corrected version must not be conflated with those failures. The comparison only addresses visual movement, not biological or combat mechanics.

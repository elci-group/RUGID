# RUGID Ladder Intimation 0.1 — native test candidate / HOLD
A stationary mounted actor receives one goal: raise both feet by six rungs (1.41 metres). The controller enumerates reachable next contacts from the existing rung and limb geometry. It selects the lagging feasible limb, retains three supporting anchors during its move, and advances the pelvis within the common reach envelope. With no feasible action it can advance the body a small bounded amount without releasing its four contacts or enter a hold. Missing rung 8 is excluded from the candidate map before the take; this is not unexpected removal under a hand. Contact transitions emerge from the rung state and reach solver; local ease/clearance arcs remain authored geometric controllers, not learned muscle recruitment.

## Native implementation
An opt-in ladderTask BodyPose activates per-source, per-LOD palm/sole support offsets derived from actual hand subtree and shoe mesh vertices, and 0.12's coupled upper-arm/forearm/hand rotation. Legs use a signed forward knee plane and preserved length; upper arm, forearm and thigh/shin render rotations follow their respective solved hinge planes. No ladder contact is delegated to the walking floor query. A moving foot withdraws, rises and is reinserted above the rung. The fixed fixture is vertical with .235 m rung spacing, .31 m half-width, .035 m half-depth, .018 m half-height. This is a character/rung contact simulation, not instructions for real-world climbing or a safety-rated ladder.

## Test limits
The fixture starts already mounted; approach, mount from ground, dismount onto platform and loss of an acquired support have not been implemented. Hands touch the rear face; no physically enclosed hand grip, finger pressure or friction solver is implemented. The static hand orientation can produce up to ~71 degrees forearm-to-hand bend. Pelvis height is planned geometrically, not derived from biomechanical force/moment balance. Feet contact a rung through a forward shoe vertex, not a validated distributed support patch. All lower and upper limits are engine design constraints, not clinical measures. No complete body self-collision, continuous-time collision, whole-title or PS4 checks. For collision findings consult final-qa*.log (rig 3 all three LODs, both fixtures) and qa6*.log (rigs 0 and 3, actual emitted source vertices). No test claims geometric clearance below the explicit reporting margin; triangle test data is distinct from vertex sampling. No production qualification. 

## Reproduce against frozen native v0.12 source
Use original source asset banks (dependency-pins.sha256), renderer and prior include dependencies, then unpack this overlay. Build via build.sh with PREV pointing at v0.10 and the original RUGID_MERGED/RUGID_BASE headers. Set TEEF_HUMAN_BANK, TEEF_TEXMAT_BANK and TEEF_TEXMAT=1 as before.

    ./build.sh probe && ./probe            # all ten source rigs, intact/gap reach feasibility
    ./build.sh native-qa                   # actual skinned native mesh audit
    ./native-qa 3 -1 3
    ./native-qa 3 8 3
    ./native-qa 0 -1 3
    ./native-qa 0 8 3
    ./build.sh capture
    ./capture 3 -1
    ./capture 3 8
    ./build.sh optout && ./optout | sha256sum # non-ladder walking regression

Actual native capture 1280×720, 24fps, silent. Original TexMat and Luminar floor receiver active. Source geometry not distributed (use project banks). 

## Final recorded test result (2026-12-30)
Kinematic feasibility: 10/10 intact fixtures completed six upward rungs; 8/10 fixtures with missing rung 8 completed, and two held at four contacts when no reachable path remained. No rejected accepted-path ticks in these runs. Rig 3 completed in 786/784 60-Hz ticks, 23/21 limb transitions, 0/2 rung skips. The two clips show that rig with original source mesh, no alternative skeletal character. Actual mesh audit of rigs 0 and 3 across both fixtures and three LODs yielded 72,010,604 rendered vertex samples, zero vertex interior samples >1 mm. **Independent full surface test failed:** on rig 3's intact/gap tests, 5,752/5,732 triangle/box SAT crossings persist even with the box shrunk by 1 mm. A triangle can cross a narrow rung when all of its vertices are outside. This is a collision integration HOLD, not a successfully qualified climb. No claim that either recorded pose sequence is physically safe. The controller's goal reach and fixed anchors pass separately. Ordinary walking's 90-frame RGB/depth stream matches previous disabled-ladder result, digest d7a6aa55a2ad295e15bc2a8eee4f954995e2276cda711aa4e56eda7ea05c031d.

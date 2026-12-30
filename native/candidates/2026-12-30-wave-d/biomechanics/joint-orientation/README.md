# RUGID ordinary-motion joint orientation 0.2

This candidate adds a deterministic orientation layer to the earlier 0.1 catalogue. It does not change any of the earlier scalar envelopes. The copied catalogue and scalar validator retain their original hashes. The new orientation metadata is an additive overlay. 418 records resolve to 48 rotation channels/groups, one scalar-only jaw group and 369 held/fixed/derived records without independent rotation. Grouped joints are not separate hinges.

## Anatomical coordinates and actual model correspondence

Use the avatar's canonical right-handed local axes: +X toward the avatar's left, +Y up, +Z forward. The basis encodes physiological positive rotations in this authoring frame. Right and left share anatomical signs: flexion mirrors in the sagittal plane, while axial and frontal rotation vectors reflect with appropriate pseudovector signs. The hip and shoulder use a bounded two-axis swing with a separate axial twist. The existing shoulder cone prevents simultaneous full elevation in two directions. Knee flexion is positive only in the neutral ordinary walk profile; ankle dorsiflexion controls pitch relative to the leg, not global yaw. Forearm rotation has one aggregate owner. Wrist and digits have explicit canonical policy axes, not radioulnar duplicate twists or an unsupported thumb saddle solver. The jaw's incisal gap has no independently solved rotational decomposition.

The ten real THUMV003 actor files supplied 42 endpoint-based frames each. Each frame has a right-handed orthonormal basis computed from the actual link direction and a projected reference direction. These are **proxy** rest-link frames, not measured anatomical joint axes or clinically accurate joint centre locations. In particular, source segments have no individually labelled landmark frames; hand/forearm/digit anatomical rest orientation and true joint pivot registrations still require validation. Geometry-derived frames and policy-axis metadata are distinct. The existing separately authored 206-identity skeletal registry remains an identity crosswalk, not a newly registered actor skeleton. Source anatomy is not re-exported here.

## Motion owner for turns

World yaw belongs to the root and contact-aware foot-placement planner. Swing feet can be oriented toward the intended new direction within the planner's constraints. A committed planted foot cannot receive a new anchor or heading through this policy; it must be released/replanted or handled by another qualified contact-aware mechanism. This deliberately conservative stance policy does not implement all possible natural spin-turn styles. Joint ankle pitch and foot-ground roll are distinct from world progression. Inside/outside thigh orientation, local hip twist and trunk/gaze movement may vary with stance and swing; the catalogue does not infer force distribution or clinical tolerance, and it does not claim any one angle distribution fits everyone. Upper body mechanical participation is part of normal locomotion, not a series of arbitrary camera-level offsets.

The ISB Part I and II recommendations establish why separate bone-local coordinate definitions matter. The published ordinary turning studies distinguish step and spin strategies and inside and outside leg motion. They motivate the separations above, not the hard-coded engineering angle limits. Six source references and concise findings are carried in the JSON.

## API

    from orientation import compose, decompose, gate, heading_check
    q = compose("hip.L", {"flexion": 0.3, "abduction": 0.1, "internal_rotation": -0.2})
    local_angles = decompose("hip.L", q)

Quaternion order is w,x,y,z. Coordinates are radians. Composing uses exp(signed-swing-vector) times twist; inverse projects twist around the declared axis, then takes the remaining swing logarithm. This avoids ambiguous Euler order in the chosen pose envelope. The unit quaternion and its negative represent one rotation. Rotations at singular principal branch boundaries, held/fixed joints, unsupported off-axis rotation and violations of known 0.1 bounds fail explicitly. A quaternion cannot distinguish extra unwrapped revolutions; use signed coordinate commands to preserve that distinction.

    legacy = {"old":"unchanged"}
    assert gate(legacy, enabled=False) is legacy

The heading guard checks a requested anchor against stance commitment, including equivalent headings across the 2π wrap. An accepted swing anchor does not guarantee that the new foot position is reachable or collision-free; that remains the locomotor planner's job. The orientation layer performs no world translation and no native in-game activation by itself.

## Reproduction

    python build.py PATH_TO_THUM_ACTOR_BANK
    python verify.py

The runtime has no external dependencies. The included tests cover scalar preservation, roundtrip, mirror signs, q/-q, rejection, stance anchors and actual actor proxy-frame orthonormality. They are deterministic catalogue and math fixtures, not game captures or individual anatomical calibration.

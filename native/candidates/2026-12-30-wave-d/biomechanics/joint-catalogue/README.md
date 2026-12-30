# RUGID ordinary-motion joint catalogue 0.1

A data-driven candidate for rest, walking, reaching and everyday hand poses. It resolves signed *joint-local* commands before a motion driver commits a pose. It does not infer joint coordinates from a mesh on its own. Rotating landscape/world coordinates into a leg's local axes is a separate rig-adapter responsibility.

## Using it

    python joint_gate.py --joint knee.R
    python joint_gate.py --validate '{"knee.R":{"flexion":0.35},"forearm.L":{"pronation":-0.2}}'
    python joint_gate.py --validate '{"knee.R":{"flexion":-0.25}}'    # refused, exits 2
    python verify.py

The input is a complete sparse pose: unspecified coordinates are neutral. Style and reflected limb frames must be resolved into anatomical axes by the caller. Inputs are radians/metres, not degrees/mm. A jaw incisal-gap command of 0.026 means 26 mm, not 0.026 radians. Signed rotation is default: an unwrapped revolution is invalid, even if it resembles a valid pose after wrapping. For engines whose *representation* is [0, 2π), opt into 'wrapped' explicitly: 350° decodes as -10°, never as positive knee flexion. No partial write: the entire command passes or raises. Empty pose is neutral. Disabled mode returns the original value unchanged; the CLI still needs valid JSON.

Shoulders have a sign-asymmetric, elliptical two-axis swing budget rather than two independent full elevations. This is an authored visual cone, not a clinical decomposition. Forearm rotation is one channel across two radioulnar articulations; a caller cannot assign the full rotation to each and double it. Coupled channels own their component motions. Ownership by itself does **not** calculate per-bone displacement. The knee walk profile has a 0° floor at neutral, not a statement that every person's passive knee ROM stops there.

## Scope and evidence

418 records are **not** 418 physically independent or individually calibrated joints. This includes named joints, fixed sites, derived contacts, aggregate controls and explicitly marked broad groups. 49 drivable control rows carry 73 axes, 106 are derived components, 72 are static for ordinary animation, and 191 have no independent command until suitable geometry and calibration exist. The 73 scalar envelopes are authored policy. Only the *observations* section claims specific measurements, with method/units/source. None is an age classifier or diagnostic.

The registry covers skull and paired jaw/ear/articulations; existing or optional tooth positions; cervical, thoracic and lumbar motion segments; fused sacrum, pelvis and rib cage; laryngeal cartilage; bilateral shoulder girdles, upper/lower arms, wrists and individual digits; hips, knees/kneecaps, lower legs, ankle/hindfoot/midfoot, both great toes and lesser toe chains. Some sutures, intercarpal, tarsal, accessory and variable articulations are grouped; variations are not exhaustively enumerated. A floating hyoid is not falsely welded to make an inventory total.

The 11 CDC measurements supply 44 group means, stratified by the reported sex group and ages 20–44/45–69. The protocol is passive, with the subject's position carried for every measurement. Wrist daily-task extrema and finger task averages are separately typed. Cervical total sweeps must not be interpreted as unilateral angles. Interincisal distances are not condylar rotations. Do not copy a regional limit onto each vertebra, use a static hallux test as a walking target, or substitute an aggregate shoulder range for a glenohumeral-only range. An independent check on shoulder context is Gill et al., [active shoulder motion in community adults](https://pmc.ncbi.nlm.nih.gov/articles/PMC7549223/): average results varied with age and side, and rotation depended on posture. Its figures are not substituted as hard limits.

## Which assets actually match?

The supplementary RUGID registry is the existing 206-identity human skeleton: 199 BodyParts3D-derived source identities plus seven named Z-Anatomy supplements. 323 catalogue records can name contributing atlas identities (205 distinct); the other 95 lack an atomic association in this canonical table or use a group that cannot be localized as a distinct two-bone joint. The remaining atlas identity is the hyoid, without a direct osseous articulation. The seven supplementary source shapes are displayed in independent non-metric local spaces. Source attribution: BodyParts3D / DBCLS CC BY-SA 2.1 Japan; Z-Anatomy / BodyParts3D CC BY-SA 4.0 for the supplement. The package includes identity facts and an original semantic crosswalk, **no** source geometry.

Ten actual THUMV003 actor headers were checked for 43 finite, nonzero links: slot 0 is shared, and 42 appendicular slots are associated with controls. The source renderer treats the 15 terminal slots on each side as five successive three-link digits with a thumb-specific axis. This does not imply forty-two independent actuator APIs. Thumb CMC/MCP/IP on three source links are an authoring approximation; no separate vertebrae, rib, jaw or toe links were found on this rig. In the donor motion-coordinate convention used for the checked 07_01, 07_04 and 35_01 clips, actor -X corresponds to performer right and +X to performer left. The THUM segment records themselves have no textual anatomical side names. Bound actor slots do not establish an anatomical joint centre, bone-local axis, material registration, measured tissue response or an in-game visual pass. The atlas and native actor are distinct representations; a crosswalk is not a new rig.

## Reproduce

    python catalogue.py
    python bind_skeleton.py PATH/TO/RUGID-Skeletal-Supplement-Source.zip PATH/TO/THUM_BANK skeleton-bindings.json
    python verify.py

No external dependencies for the runtime or test suite. JSON Schema is supplied for toolchains that support draft 2020-12. The registry and input actor geometry are not redistributed. Binding receipt stores the source CSV and ZIP hashes and the ten actual 43-link header hashes. No clinical load, failure, impact, tissue damage or real injury simulation.

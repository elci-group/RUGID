# TEEF articulated vehicle door mechanics: native candidate 0.1

**STAGED / HOLD for whole-title admission.** This is a C++17 mechanics component
and source-backed test adapter linked to the genuine recovered TEEF native
`park.hpp` coordinate type, not a modification of the live title or a Blender
asset transformation service. It complements the asset/cabin revision work.

## What is implemented
- One generalized degree of freedom per door leaf, positive travel measured in
  radians for swing/hinge, metres for sliding and plug-slide. The rail guide
  path has an extraction phase followed by sideways travel; travel is not a
  normalized animation percentage. Door meshes, glazing, handles and trim
  use the same pose transform without shader changes.
- 120 Hz fixed step, bounded command torque/force, nominal mass/inertia,
  acceleration projected through the centre-of-mass Jacobian, viscous and
  dry friction, finite-width physical detent hold, handle-release gate and a
  low-speed latch capture window. Intermediate positions can remain still
  under small loads, not pinned by a looping animation. A high enough external
  force can overcome friction.
- Shared rigid transform for the skin and collision boxes. Oriented-box
  separation (15 axes) with conservative advancement using a bound on vertex
  travel. Validating stable-obstacle IDs prevents order-dependent input
  differences. Thin static obstruction between clear endpoints blocks the
  leaf and a reverse command can free it. Obstacles are static relative to
  the chassis during one 120 Hz tick; moving pairs and initially penetrating
  geometry are the calling collision solver's responsibility.
- Per-impact cosmetic permanent depression and wear are separate from guide
  damage (increased friction, reduced actuator effectiveness and jam) and
  latch damage (loss of capture/retention). An explicit impulse/energy event
  from RUGID cannot increase generalized kinetic energy by more than its
  supplied energy. A clamped contact reports generalized reaction impulse and
  kinetic loss; it does not itself apply an equal/opposite chassis force.
  The caller must route it once through the pair solver, not double-apply it.
- 152-byte canonical little-endian, spec-fingerprinted state, deterministic
  replay and sparse per-door record changes with base-hash and atomic
  application. FNV-1a detects ordinary corruption; it is not a security
  signature. The scheduler can avoid ticking settled dormant doors to omit
  them from a diff; every explicitly stepped door changes its tick counter.

## Asset contract
`Spec` includes stable nonzero ID, right-handed native coordinates (X forward,
Y up, Z side), closed-position pivot and signed unit hinge/slide direction,
closed-position centre of mass, finite positive travel and physically
appropriate positive resistance and masses/inertias. Plug-slide adds a
perpendicular unit plug axis and positive plug distance/offset. To use a
piecewise input path from authoring: a DLR leaf with .125 m plug and .755 m
slide has `plugOffset=plugDistance=.125` and `maxQ=.880`; the .655 m
variant has `maxQ=.780`; an authored signed 1.186823845-rad cable door uses
the signed unit hinge axis and positive maxQ.

Each door owns 1–16 right-handed closed-pose OBBs (centre, positive half
extents, local basis); panes and shell are carried by the same q. The importer
must separately prove shell/door ownership, pivot precision, door jamb and
hinge clearances, glazing stack identity preservation, rest-to-open mesh and
cabin collision checks, plus internal geometry/trim interactions. Unknown
doors or inaccessible inner cabins cannot be promoted by this solver alone.

The panel's aesthetic field contains the strongest dent (metres, closed
local contact and signed direction), plus monotone wear, guide/latch damage.
`dentVertex` is a smooth local field for designated painted deformable
skins. Do not apply it to glass, handles, hard beams or cabin trims.
The collision proxy remains a conservative rigid enclosure until actual
deformed collision mesh qualification. Multiple spatial dents and parametric
TexMat paint-layer failure are future tasks; no fake fractured glass.

## Evidence
- `native-test.cpp` runs 4 mechanism fixtures, independent obstruction sweep,
  detent comparison, deformation, partial binding and terminal jam tests,
  latch damage, native coordinate transforms, atomic corruption rejection,
  6,000-tick deterministic replay and a 1,000-door/120-tick host scaling
  case. Nominal per-door state object is 128 bytes, checkpoint 152 bytes.
- `nissan-rear-source-receipt.json` is the exact rear-door subset of the
  road model audit receipt: source Nissan Patrol 2021 two rear doors, each
  five OBBs and source pose checks, source SHA-256 retained.
  `nissan-source.hpp` pins those source geometry values exactly. Two genuine
  source-derived doors test exact 70-degree travel/signed axes, all 400 OBB
  corner pose comparisons, active native collision in a placed chassis frame,
  exact intermediate holds, reversal/re-latch, visual dent output, functional
  jam and persisted damage. Their mass, inertia, actuator and damage
  parameters are illustrative **not OEM calibration**.
- `*.expected.log` contains deterministic proof; runtime timing is separate
  in stderr. Reproduce against the recovered source with
  `./reproduce.sh /path/to/TEEF/source /new/path/outputs`.
  Source header pins ensure the native adapter is using the expected actual
  recovered TEEF code. For standalone mechanics only include door.hpp +
  snapshot.hpp.

HOLD: actual title gameplay hookup/interaction prompt, real full-body RUGID
pair impulse and dynamic moving-pair CCD, full chassis/door jamb clearance,
latch detector alignment, mechanical linkage shape and inertia calibration,
bus/rail interlocks, passenger safety, detach/crumple, TexMat optical fracture,
production cabin assets/mesh colliders across every vehicle, GPU/PS4 and
console execution. Nothing here converts unclassified or overlapping donors
into production vehicles, and this does not certify real-world hardware.

Sanitizers: native, UBSan and ASan deterministic stdout are byte-identical.
LeakSanitizer is disabled specifically because its ptrace-based environment
check is unavailable in this container; memory safety was tested by ASan,
not a leak audit.

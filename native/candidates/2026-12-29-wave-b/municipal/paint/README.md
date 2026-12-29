# TEEF Municipal Bus Road Paint TexMat 0.1 — native candidate (HOLD)

## Scope and source admission
The layer represents paint as a coating over an existing road surface, not a floating mesh or screen-space image. It supports yellow bus stop cage edges, broken outer lines and BUS STOP wording; red wide/double kerb variants; solid or broken white bus-lane boundaries and BUS LANE wording. Dimensions are configurable and the example uses 3 m width, 0.2/0.1 m line strokes and 1.6/1.0 m dash/gap. The elongated stroke alphabet is a procedural prototype, not the prescribed Transport alphabet outline. Markings must be selected from site-specific evidence, not merely inferred from a stop's type.

Design sources:
- [TfL Accessible Bus Stop Design Guidance, 2017, p26](https://tfl.gov.uk/cdn/static/cms/documents/bus-stop-design-guidance.pdf#page=26): normal width 3 m, 2.7 m where appropriate; different kerb restrictions require the correct marking variant.
- [DfT Traffic Signs Manual Ch5, section 11](https://assets.publishing.service.gov.uk/media/5c4ace6ded915d38a0611abc/traffic-signs-manual-chapter-05.pdf#page=114): elongated BUS STOP and BUS LANE legends.
- [TfL bus priority design guidance](https://content.tfl.gov.uk/bus-priority-best-practice-design-guidance-nov-2025.pdf#page=32).
- [Hackney Council Mare Street/London Lane decision, January 2025](https://consultation.hackney.gov.uk/streetscene/mare-street-bus-2/results/dpd-marest-londonln.pdf): the historical photographs show bus cages, but relocation and present paint boundaries are not established. No current cage geometry was inferred from the photographs.

The separately delivered Luna canonical London register has 20,039 active BCT stop points, of which 18,877 are marked (1,126 hail-and-ride and 36 custom), and 1,232 TfL bus-lane reference features covering 267.152 km. It has zero survey-admitted paint polygons. `source-register-audit.py` pins the complete ZIP and independently verifies the admission fields and counts. Point-only and reference-line inputs fail closed, even in preview. A sourced photo-aligned approximation can be enabled explicitly in a preview registry only. The normal runtime requires surveyed or independently verified marking geometry plus an owned carriageway surface ID. Actual source stop/lanes instantiated here: **zero**. The visual/native fixture is explicitly synthetic.

## Coating semantics
Stable IDs and persistent integer wear state (days, axle passages, rain minutes, generation). Wheel-path-biased abrasion, coarse and fine world-locked adhesive loss, pigment fade, increasing roughness, directional micro-normal candidates, anti-aliased stroke edges; paint coverage is bounded and monotonic under incremental exposure. Repainting is explicit, restores the original fresh coating properties and advances generation. These are illustrative rates, not empirical London thermoplastic service-life parameters. Nonpainted substrate remains exact. Overlapping cage material wins over a lane line. Grid lookup is bounded by local active registry, orientation / phase / segment flags are caller supplied. Existing source geometry, depth and road colliders remain untouched.

The Frame patch uses actual perspective-correct historical GROUND world coordinates; existing base diffuse texture is blended with paint pigment before native wet and lighting terms, with approximate coating roughness modulation. The older ground shader does not expose a proper per-fragment micro-normal/BRDF hook, so candidate normal gradients are returned by the layer but not used by this particular adapter. A full DLT/PBR, longitudinal curving road-edge and per-axle wear binding require further integration. Immutable active registry and ownership callback must remain stable across render workers. No global London frame rate, live game install, or PS4 qualification is claimed.

## Verification
- 36,720 numerical samples plus gating, overlap, malformed geometry, monotonic wear, overflow and repaint checks; O2 and UBSan logs exact.
- Actual historical RUGID Frame source (SHA-256 below), exact 75-page cooked TexMat bank. 1280×720 native two-triangle ground fixture, 11,972 fresh paint writes, 1,794 aged writes, 11,880 changed geometry pixels, 11,871 aging changes, zero background changes. Depth, repeat, disable/legacy and repaint frames exact. O2 and UBSan logs byte-identical. This does not establish a physically calibrated final shader.
- Original renderer source SHA-256: 87103797ddbd063549cbb092cd750633334c5266749f83653c787cdb33a1a81d
- Original bank SHA-256: 78db014ba58e863dbf8b9caaeb818d7262e341e5c8b268b58edf10ffe38c23c1
- Complete Luna archive SHA-256: fd5ad29e95f4c56fab9e1ec72ab6bc4d7d45615a23a6a797081fdf99e5f5f0d0

Run `./verify.sh /path/to/exact/native/headers /path/to/native-bank.bin /path/to/London-Bus-Register.zip`. Requires GCC C++17, zlib, and full historical source headers. Original bank and registry are separate user assets. The next gate is surveying actual painted line endpoints, kerb side, surface ownership and stop approach direction, then applying the verified features to real native ground.

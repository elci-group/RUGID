# RUGID Retina 0.1 — perception-point observation candidate
**Headless C++17 core and isolated existing RUGID native host integration.** Retina is an observation stream, not omniscient world state. The caller gives an eye pose; bounded probes return actual geometric surface evidence. The sampled state and an independent RGB8 image input can be replayed byte-for-byte. The consumer receives a canonical frame or contextual inference packet rather than raw world internals. This candidate is not a complete vision model, a calibrated human retina, live title integration or a PS4 benchmark.

## Scene-bound ordinary observation
- 104° horizontal × 72° vertical reference angular field. Foveal ±12° samples at 2° angular spacing (169 rays), mid-window ≤30° at 6° (96 additional), and coarse periphery (46), total 311 directions. These are transparent, testable **square angular lattices**, not biological receptor counts, lens blur, actual acuity or photorealistic pixel reconstruction. Eye basis is validated orthonormal; position and basis stored as exact binary64 sample metadata. Cuboid intersection has bounded 24 m range / 15 mm near clip; at most four contributing layers, explicit low-transmission uncertainty. The initial scene supports axis-aligned solid cuboids, not arbitrary mesh BVH, animated hair, lens optics, physically correct refraction or diffraction. Occluders and benign object use exact same cuboid dimensions in the native renderer.
- Each sample contains its angular position, hierarchy band, evidence flags, first observed surface token and millimetre distance, rear opaque surface token/distance only when actually resolved through a sufficiently transmitting surface, simplified RGB and evidence confidence. Color uses explicit ambient + directional response and bounded slab-alpha integration; not equivalent to native Luminar RGB or optical ray tracing. Anonymous numeric tokens identify only sampled fixture surfaces; no person identification, surveillance, or hidden scene registry. Unsupported/under-sampled regions stay unknown. 
- A region query takes an external prior point, angular support radius and range tolerance. Nearest actual sample supplies approximate evidence: visible at similar depth, occluded if a nearer opaque surface blocks its ray, out_of_view outside the declared field, unknown if no suitable resolved sample or beyond range. This is evidence near a ray, not proof of every spatial point within a cone, nor an identifier for a hidden object. An off-grid tiny test object remained unknown rather than hallucinated absent or visible.
- Contextual inf-packets aggregate only observed opaque surfaces, including sample support count, center/peripheral hits, filtered transmission count, mean observed color/range/world hit position, and confidence. Confidence is a configured evidence weight based on band/transmission/support — not a trained probability or guarantee. No complete object detection, segmentation or material classification beyond the fixture evidence. Opaque hidden recolor/token/position mutations leave encoded bytes and inference summary identical. Below-transmission-cutoff rear surfaces are unresolved regardless whether any hidden object exists.

## Lossless observed-state transport
The canonical RET1 format stores each accepted sampled field without padding: exact sampled fields, quantized millimetre range, raw RGB8 and confidence; no promise to reconstruct unsampled world geometry. Stored eye position and basis are binary64; sample angles are integer degrees, no per-frame hidden-state hash. A decoder validates lattice, flags, token/depth consistency and orthonormal basis. RDT1 contains bounded byte-range updates or complete fallback, length checks and checksums of prior and resulting state (FNV1a64 for accidental corruption, NOT cryptographic authentication). Exact lossless replay of already encoded perceptual data, including unchanged packets, and byte-identical JSON recontextualization.
 
Direct RGB1 input supports bounded uncompressed RGB8 (16 MiB payload limit including header). The raw image bytes remain independently exact; deterministic sampleImage maps the reference angular lattice to source image coordinates, reads actual sampled pixel bytes and admits no guessed depth or occluded objects. For input frames without camera intrinsics this is a reference-normalized sample layout, not calibrated angular vision. Native review-camera input proof exercises this path without claiming the review camera is the actor eye. No image format decoding, compression guarantee, HDR, VVF video stream or true optical losslessness asserted. Full-state fallback if a delta would be larger than complete bytes.

## Native ordinary task
The actor has the goal “approach an observed blue object.” The controller consumes only the decoded perception frame and own root/tick; it has no scene/hidden token, target location or panel-event flag as a decision input. It selects sufficiently supported currently observed blue samples (≥3 including ≥2 foveal, confidence ≥.55) and derives the movement intent from their mean hit location. An observation older than nine ticks is disallowed. The existing physical BalanceWalker still uses its ordinary ground/hinge contact provider. The eye origin is the actual native renderer head-point witness plus a small forward offset, oriented by source head pose and character world frame; it is not separately rigged eye pupils or vergence. Controller stops at a configured near-object standoff.

Three runs from same source actor:
- Opaque panel: 650 ticks, no observed blue object, no approach command, exact stationary root.
- Opaque panel with altered hidden target color and token: byte-identical per-tick trace, observation packet digest and stationary root.
- External panel move at tick 120 (2.0 s): first fresh blue observation and approach command at tick 120, holds at tick 517 (8.617 s), actual final root (-.00668, 3.32070 m). No pre-reveal motion. Sampled observed surface point, not known hidden object coordinates, drives locomotor intent. Third-person review camera can see the scene around the panel; inset is the actor's actual sampled rays, with gaps kept dark.

Native audit: 1,950 full source poses and 30,392,700 original near-LOD emitted vertex samples; no obstacle AABB overlap or rejected poses, zero planted-anchor slip. The revealed path minimum whole-body sampled AABB separation from obstacles .461648m. This is conservative discrete-time near-LOD horizontal AABB check, not swept/self-collision. Native locomotor independently validates accepted support lengths and floor for its original LOD abstraction. Frame traces are replay-hashed. Actual ray observations at 15Hz, movement at 60Hz; 152,079 rays from the three native runs. Capture also verifies actual input RGB frames prior to review overlays.

## Independent tests
- 32,004 independent face-triangle ray oracle comparisons (Möller–Trumbore, not the slab equation), exact first surface token and max random hit-distance residual 3.55e-15m in synthetic cuboids. Includes explicit inside, parallel, grazing and range cases. Unit test world and native fixture are ordinary, non-human objects only.
- Query states and insufficient angular support verified; no hidden-state leak from opaque hidden mutation or low-transmission-filtered rear-surface mutation. Simple 75%-transmitting slab first hit 1.8m, resolved rear surface hit 3.8m, reduced confidence 191/255. Layer/attenuation limit leaves rear token unknown. Glass is simplified headless optical test, not native translucent glass proof.
- Across 240 temporal frames, 311 rays per frame, 1/4/8 worker records exact; decode, delta reconstruction and recontextualization exact. 1,966,080 canonical bytes, 760,245 delta bytes in that fixture (not universal compression ratio). Malformed base, mode, size, corruption, image dimensions and NaN rejected. Direct 160×120 input RGB tested exact. Separate native 720p review-frame input exact checks and sample mapping in capture.log/native-rgb-samples.csv.
- 120-cuboid local CPU benchmark in headless-final.log. Thread creation per frame means eight workers may cost more than one or four. No production/GPU/console claim.

## Reproduction
Use original native 0.13 include dependencies/human assets identified in dependency-pins.sha256; standalone perception tests have no renderer dependency.

    g++ -std=c++17 -O2 -pthread test.cpp -o test
    ./test
    ./build.sh
    . /tmp/rugid-movement-v010-astra/env.sh
    ./native 0
    ./native 1
    ./native 2
    ./native 1 media
    sha256sum -c first-traces.sha256
    python3 verify.py
    ./overlay.sh

Source candidates only; no production repository changes. Native actor renderer proof uses existing human/TexMat banks and Luminar floor-shadow receiver, no new source character or hidden biological/injury model. Raw 720p RGB8 input is tested in memory, not redistributed. Compact sample packets and inf summaries demonstrate observation protocol independently from the preview.

## Scope and transport limits
Maximum 2,048 validated cuboids, 311 selected rays, four contributing first-surface/slab layers and 16 MiB canonical input payload. Ranges beyond 24m remain unknown inside view. A region reported occluded means the selected angular evidence had a nearer opaque return, not that any particular hidden object is known to exist. Near-clip/edge behavior was checked on exact cuboid faces; overlapping coplanar different-material geometry has no qualified physical resolution. The ordinary physics ground provider is distinct from the high-level visual goal consumer and can reason about contact geometry; this does not give the Retina inf-packet access to hidden scene objects.

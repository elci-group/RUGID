# SOL legacy façade TexMat parity 0.1 — opt-in native candidate (HOLD)

## Deliberate scope

The historical E20 fallback `Frame::buildings()` sets generic façade atlas ID 8+(building.id%3), or 10 for type 5. All three IDs already have exact matching 64² cooked stock TexMat tiles in the recovered project. Instead of guessing wall construction from a building address, paint colour or wall orientation, this candidate tags only that proven wall-face submission site and links original atlas ID to original corresponding material ID (8→8, 9→9, 10→10). The texture ID, texture bytes, per-vertex lighting and UVs, LOD, source geometry and fog remain the same. `Frame::wallFace` passes the explicit material tag through native clipping/binning. The existing `finishTexmat` handles only the diffuse term; the original alpha-derived lit façade term remains exactly unchanged. No globally remapped textures, no new texture page, no assumed measured actual façade material.

Existing `TEEF_TEXMAT=1`, active Luminar/native optical flag and `TEEF_WALL_TEXMAT=1` opt-in required. Default disabled. Missing/invalid bank and invalid tags fail closed before any materials are written. Unknown SOLID, dedicated district pages, untagged geometry using the same source ID (including special glass/fixture/landmark paths) and non-wall calls keep existing routing. Per-triangle tag is 4 B; candidate Tri size 148 B in x86-64 build (vs 144 B before); adds 440,000 B if all reserved 110,000 triangles are allocated plus small per-band counters. Test-only pixel mask compiled only with SOL_WALL_PROBE. No target PS4 performance claimed.

Actual earlier E20 archive `Teef-E20-Source.zip` park.dat has 3,864 building records; 3,860 use the common generic fallback rule (1,286 original page8, 1,291 page9, 1,283 page10). Four special landmark type paths explicitly excluded. Counts are source eligibility, not 3,860 live rendered upgrades or physically calibrated wall materials. Optional high-quality replacement and procedural facade culling still apply.

## Native proof

Independent historical Frame renderer source from approved recovery kit (SHA fcf4d74a7674ad0be13a14507c3b007e5686d0279190f31dbb1b2fdec42e7edc) plus separately pinned recovered scene.hpp (SHA 00e12eefd653af97ea91e4f89cb56fecb1c0999ff5cfb24f3718cd9af7c05cc7). Exact extraction of original/patched Frame::buildings() method was compiled in isolated real native host, not a production executable or an exact P0 RC1 integration. Three actual archived building records selected by original atlas ID and existing footprint, no artificial material remap. Synthetic diagnostic camera/light and ground height from archive. Compare 1280×720 A/B:

- Page8 source 1720294014: 8 tagged submissions, 991,225 material writes; zero changed pixels because actual stock tile has flat normal XY=128 and AO=255; existing relative optical term neutral. The binding passed, not a visual upgrade. Future calibrated smooth-surface transport remains separate.
- Page9 1927376410: 12 tagged, 989,035 material writes, 166,129 changed pixels.
- Page10 1286621048: 16 tagged, 581,041 writes, 95,031 changed pixels.
- All 3 exact geometry and depth, repeat, same-ID untagged control, Luminar-off equivalence; 0 changed pixels outside union of tagged wall writes. Pixels are comparison counts, writes can include prior overwritten samples.
- Clipped native triangle retains tag across 2 exact matching submitted triangles; unknown SOLID and pre-existing dedicated53 page output untouched (41,820 original dedicated material writes and zero new wall samples).
- Missing and corrupt banks give exact previous output and no new writes. Separate original and patched-disabled binaries matched every byte of three raw RGBA/depth pairs plus identical startup line (22,118,461 bytes, SHA in raw-exact.json).
- Diagnostic preview scaled from 1280×720, not live traversal or independent real façade texture realism.

## Unresolved

2659 east-buildings.tlb raw footprint/height-only fallback records have no mapped wall texture ID (SOLID tint); historical material meaning cannot be inferred. Keep held for semantic source-binding; do not choose concrete/brick arbitrarily. Historical district mixed role0 triangles, optional missing high-quality banks, missing Highbury21–25 layers, special landmarks and unclassified components remain separate work. Existing explicit 50/53 route-context layers and all existing district material role routes unchanged. No user asset banks or existing production files overwritten.

## Reproduce

Use exact historical renderer headers from approved `TEEF-Pilot27-Exact-Neutral-Rest-Recovery-Kit.zip` (recovered renderer SHA in source-pins), separately recovered scene.hpp SHA, stock bank and historical scene asset root and Python 3 plus C++17/zlib/pthreads. Run `python3 verify.py HEADER_DIR SCENE_HPP SCENE_ROOT` from extracted candidate. Original bank SHA bcbbcb60f45abe4800a6e46a9739dd336a174afd760b37b87f69112c8142a510, three page pins included. Inputs not duplicated. Render patch and scene patch are independently source-pinned; apply to copies only, not blindly to another version.

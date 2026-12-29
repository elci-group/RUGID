# RUGID-AI-001: Linux doorway proof

## Result and reproduction

Pinned RUGID baseline 1660da7d0d5ac620ec0935bebbb79aae9e6db97a. The implementation is a candidate patch, not a mainline publication. It does not modify Cargo dependencies or the lockfile. This application explicitly uses the Linux headless renderer.

Run the following from the RUGID repository with Rust, Inkscape and Pillow installed:

    sh tools/rugid-ai-001-qualify.sh
    deliver --spec deliver-rugid-ai-001.toml --strict --format json
    deliver --spec deliver-rugid-ai-001-release.toml --strict --format json

The qualification must succeed. The separate release command is expected to fail until P1–P10 are admitted. To inspect interactively with an SVG viewer:

    cargo build --locked --no-default-features --bin rugid_asset
    B=target/debug/rugid_asset
    source=demos/assets/doorway.rugid-boxes
    "$B" validate "$source"
    manifest=$("$B" cook "$source" work-vault)
    "$B" inspect work-vault "$manifest"
    "$B" render work-vault "$manifest" fine open doorway.svg
    "$B" activate work-vault none "$manifest"  # optional, only on an empty active slot
    "$B" active work-vault

RUGID renders the indexed native mesh into SVG paths using the existing Renderer. Inkscape is only used for independent visual raster checks. The original P0 proof used standalone static sweeps. The later opt-in [gameplay physics slice](RUGID-PHYSICS-001.md) uses the same cooker output during tick() for registered sphere bodies; it does not add dynamic pair or hinge response. Panel present/removed is an explicit instance configuration, not a hinge simulation.

## Design and contract

- The owned recipe declares integer millimetres and a Y-up basis. The cooker validates inputs and writes metres into a bounded little-endian component table with distinct IDs, material slots, collision policy and pivots. The runtime does not read the source recipe.
- RGD v2 writes bounded little-endian static indexed meshes; one reader preserves exact empty-header v1 compatibility without accepting an absent claimed payload. LOD fine subdivides box faces into four quads; LOD coarse uses one. This is a procedural test, not a general simplifier.
- The local Vault keys immutable objects by kind plus SHA-256 of bytes, verifies digest on load, syncs staged data and links each blob without overwrite. Manifest publication occurs last. An explicit local compare-and-swap activation validates every dependency, then syncs and atomically replaces the selection pointer under an exclusive lock. Stale promotion refuses and old roots remain available for rollback. Production release management and garbage collection are outside this patch. The Vault directory must be privately controlled by the developer.
- The independent contact oracle sweeps a 0.48 m radius sphere through the 1 m aperture (20 mm clearance per side). A separate radius 0.04 m sweep hits the right jamb at half-open timestep fraction 0.435 (within 0.001) with contact depth −0.09 m (within 2 mm). Both LODs use the same physical parts. The present panel blocks the centre path; removing it retains the authored off-centre pivot in the asset record.
- Every open raster sample checks aperture background, jamb, lintel and exterior; a present-panel capture checks the centre material. The verified candidate changed only 13 out of 560,000 pixels between the two open LOD renders (tiny edge raster differences).

## Dependency and release notes

| Boundary | Verified finding or limitation |
| --- | --- |
| RUGID / IronBeam | Verified checked-out legacy writer only wrote its native header, with no payload. The old loader read 32 bytes into a 40-byte header type. V2 fixes the static data path; existing Blender import still returns an empty document on this baseline and is not claimed supported. CAD conversion is not qualified. |
| Gavi 6d1819199485edbd798d34fd4b0d330d2764fb10 | Existing GY-GVA/0 is a graphical vector array (paths, styles, instances, opacity), not a raster PBR texture or mip container. Its public contract stays unchanged. |
| P1 next decision | Keep GVA vector material sources; the separate TXM companion candidate in Gavi provides typed albedo/normal/ORM planes and bounded supplied mip tables. RGD resource binding, GVI comparisons and GPU upload remain open. A material ID or coloured test swatch is not P1 texture qualification. Independently verify linear normals/ORM and sRGB albedo before target GPU admission. |
| Padagonia 203ec05eed8340f9a8b8fd91a489e944e33ad5a0 / VVF acb495985fa11b9af7130132e07303f6ae685402 | Reference commits identified; neither integrated or asserted as runtime-ready in this proof. VVFA can be evaluated through the pinned VVF tree media capability separately. |
| Release | No mainline edits, package upload, GPU or PS4 hardware run. Not a LMA/Teef production integration. |

Owned doorway fixture is distributed with the source under RUGID's MIT licence.

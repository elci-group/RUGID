# SOL Wave 11 — Common club-rush material lineage recovery
**Status: isolated native CPU optical proof PASS; visual, browser placement, live title and PS4 HOLD.** This is a remediation of an existing source model, not a new species, new asset, or new physical model. No deployment, push, source replacement or purging has occurred.

## What was missing
The exactly shipped ClubRush.bin.gz contains 39,952 triangles, constant per-face sRGB tint and the single browser role byte 98. It retained source geometry but lost every authored MetricUV and the seven organ-specific TexMat roles. The original ELBIO-T027-V01 full master (85 meshes / 158,752 triangles) is already an authored exterior proxy, and the exact browser adaptation intentionally omitted detailed glumes and filaments. Its original browser startup also explicitly skips aquatic flora_low; neither this package nor the native test changes that placement gate. We do not claim this asset is currently visible in the playable build.

## Source-bound repair
Fresh Blender 4.3.2 reopen reproduces **all 1,917,696 ordered position/RGBA bytes** of the shipped LOD; no extra geometry or inferred UV projection. The sidecar stores each original triangle's source material role and six exact authored UV float32 words. Independent scalar source audit enumerates source objects and triangle IDs separately from the vectorized export, compares each stored position/tint/UV corner byte-for-byte, and computes exact rational UV determinants. All 39,952 faces (119,856 corners) qualify; minimum determinant 0.0029136016964912415, 0 held. Source object-ID ledger included. Roles:
- 71 epidermal cuticle, 8,460 triangles;
- 72 branch/peduncle/young culm, 6,592;
- 73 bract and basal lamina, 2,304;
- 74 papery dry sheaths, 2,160;
- 75 chestnut spikelet glume, 14,880;
- 76 scarious glume margin / filament role, 1,152 (only retained original subset);
- 77 rhizome/fibrous roots, 4,404.

Recover actual original procedural optical pages 71–77 from Wave16 archived bank (seven 64² RGBA pages, normal XY/roughness/AO, exact hashes in pages.json). They are a separate source-private bank, **not global page remapping**; prior global 71–77 retain their own original meanings. Private 7-level native mip bytes 152,908; independent native full Bank comparison all 49 role/mips exact, including roughness normal-variance filtering. Authored values remain qualitative optical proxies, not measured plant BRDF or translucency. Binding is source-specific and opt-in; the runtime pins full geometry and both sidecars by size, CRC and FNV64, with external SHA-256 provenance. This integrity gate is not a claim of cryptographic authentication. Source binding uses ~1,118,656 payload bytes; original and candidate Tri records both 152 bytes by reusing padding for the scoped role. Private material allocation and source binding remain title/PS4 budget candidates, not measured whole-title footprint.

## Actual native matched 720p check
Built original historical SOL Frame and candidate against exact source headers. Original flat source triangle position, color, order, SOLID rendering, fog, lighting and depth are unchanged. Explicit source-bound per-triangle scope restores UV and private page only; a same-source flat clone in the whole view, overlapping neutral controls, and a stock DIESEL receiver using the *same numeric global page 71* remain unaffected (47,394 actual existing stock-page writes across all views, original/candidate exact count). No global bank modification.

| View | New private TexMat writes | Final target pixels | RGB changed | Max channel delta |
| --- | ---: | ---: | ---: | ---: |
| Whole | 29,433 | 17,317 | 7,094 | 1/255 |
| Fertile culm | 46,139 | 25,790 | 11,918 | 4/255 |
| Basal dry sheath | 700,025 | 318,475 | 170,916 | 10/255 |
| Total | 775,597 | 361,582 | 189,928 | 10/255 |

Zero changes outside the final target role mask; all original disabled RGB/depth exact; on/off depth exact; repeated and O1 UBSan candidate exact; Luminar disabled and TEEF_TEXMAT disabled original pixels exact. 11 mutated/short/missing/resigned source/role/page guards rejected; ten valid-source malformed sidecar cases render exact legacy fallback. Reusing the exact Binding or Bank after failed reload proves old state revoked, valid reload works. The proof chart uses downscaled unaltered source-native on/off captures and an amber changed-pixel mask. All raw RGB/depth SHA256 and exact per-role counters in native-proof.json.

## Explicit remaining HOLD
- Colour differences are intentionally restrained optical restoration, not a dramatic art overhaul. At whole distance max delta 1/255; basal close view reveals optical modulation but facets remain visible. Root base and omitted glume detail are inherited.
- This is scoped historical native CPU Frame with real original source LOD. Not WebGL integration, live map placement, wet plant physiology, true measured transmission, lifecycle, GPU or PS4 qualification. No assertion of SOTA, no upgraded catalogue admission count. Actual aquatic placement gate remains unchanged.
- No original external reference image pixels are included. Original authored ELBIO geometry is not duplicated here. Source archive / native prerequisites are external user assets, with exact pins.

## Reproduction
Run reproduce.sh with the verified historical SOL merged source directory, original authored ELBIO-T027-V01.blend, exact shipped ClubRush.bin.gz (assets folder) and original Wave16 proof archive. It reopens source, independently audits source corners, regenerates raw geometry and sidecars, verifies native dependencies, patches the exact historical host, compiles original/candidate/UBSan probes, compares the private mips against the prior full bank, then runs the matched guards/A-B tests and review. The geometry/raw renders and build binaries are not distributed; they are generated in scratch. Reference metadata and original licence receipt retained. Source master SHA 91861b21eac6260e4b39be8541173d5fcb0fddf6c16631325f6ffffb01988921. Exact deployed compressed stream SHA 03b95032c79e6fefadba3ac56d63651f7901fbf6adad1ae99241b7c45d977fe3. Exact raw stream SHA 89b1da4990f6f2e328f312e28a8b1d5c69fb3a84d5fa8a79c43579675b9de01a.

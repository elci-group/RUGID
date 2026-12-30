# SOL Wave 07 — H06 authored optical coordinates

**Isolated native candidate**: replace synthetic optical-coordinate projection with source-authored, full-precision UVs on **50 H06 LOD0 skin faces**. No geometrical or diffuse/atlas changes. The underlying model still has conspicuous eyebrow/eyelash aliasing and garment/head silhouette limitations; this is not a cosmetic overhaul or production admission.

## Exact source and evidence
- Original H06 THUMV003 and archived CHRUV002, three LOD triangle counts 26,465 / 6,215 / 1,771. Archive, base OBJ and source asset SHA-256 receipts in source-audit.json. MakeHuman author OBJ (CC0, attribution retained in source package), H06 source shape recipe and unchanged H06 1024² skin atlas.
- Reconstruct the documented morph recipe. Common coordinate recentering is inferred only from 3,781 unambiguous position+quantized-UV control observations unaffected by suspect triangles. All three distinct author corners must come from one unambiguous body polygon and round-trip exactly to stored quantized positions and UVs; source float32 UV orientation and conditioning must pass the unchanged native determinant gate.
- 489 LOD0 prior diagnostics: 444 skin, 45 other materials. 110 skin have complete author-corner correspondence; 50 pass the existing native 1e-6 determinant/conditioning gate; 60 held below gate, 334 unresolved skin lacking complete corner provenance. Remaining 439 LOD0 diagnostics and all lower LOD diagnostics are held. Other materials comprise 12 joggers, 4 brushed zip slider, 1 ankle-knit, 2 webbing and 26 woven crossbody.
- 1,412-byte sidecar carries 50 face IDs and 300 authored float32 optical coordinate values. Reproduce script pins all renderer/source identity and validates source bank hashes; reference probe checks sidecar structure, face bounds/uniqueness, baseline fixed+skin flags, determinant, exact round-trip UVs, truncation and trailing data. It is a source-pinned test fixture, not a new production loader.
- Separate verifier checks each of 150 source vertex+UV corner records against actual author polygons and exact packed position/UV re-quantization.

## Actual native A/B (1280×720)
| View | admitted pixels visible | RGB changed old projection→authored | packed→authored on admitted pixels |
|---|---:|---:|---:|
| Front | 7 | 5 | 5 |
| Side | 6 | 4 | 3 |
| Hand A | 52 | 47 | 28 |
| Hand B | 48 | 43 | 18 |
| Total | 113 | 99 | 54 |

Maximum channel delta 3/255. All changed pixels independently lie on the admitted visible-face mask. Geometry depth, non-target pixels, disabled mode (TexMat/Luminar), repeat renders, and both lower LOD outputs exact. Eight malformed sidecars rejected. Existing layered skin stack remains active, with two layer reads per sample; no new pages or altered materials. Preview contains real native raster crops (yellow differences visually amplified; colour values not amplified in actual native output).

## Reproduce
Run bash reproduce.sh with the historical renderer and source archives (paths overridable), Python3/NumPy/Pillow/C++17/zlib on Linux with memfd and writable transient /dev/shm. No character mesh or texture files are redistributed. The archived CHRUV002 baseline is read into memory, not duplicated to disk; native previews are staged temporarily. No game-default activation, console qualification, live-title integration, or changes to any existing original assets. Further admission requires exact predecimation corner lineage, verified conditioning and visual review (not guessed optical UVs).

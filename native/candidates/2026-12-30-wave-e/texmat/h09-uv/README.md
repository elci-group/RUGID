# SOL Wave 06 / H09: authored TexMat coordinates

**Candidate:** Replace the earlier synthetic optical-coordinate projection on **59 H09 LOD0 skin triangles**, and only in an isolated native opt-in proof. The correction preserves the original UV chart and existing TexMat roles. This is not a character visual overhaul.

## Source and admission
- Exact H09 THUMV003 and archived CHRUV002 (26,242 / 5,620 / 995 LOD triangles), plus the MakeHuman author OBJ (CC0; attribution retained in its source package). Archive and author input SHA-256 are recorded in the receipt. The comparison reads the existing H09 1024² base-colour atlas in place.
- Recreate the documented H09 shape recipe; fit only the archive's common coordinate recentering using 5,113 unambiguous observations from control vertices that do not touch suspect faces. All three recomputed source positions and original UVs must round trip to the exact packed values and come from three distinct corners of a single unambiguous source polygon. Full-precision UV winding and conditioning are checked.
- LOD0 starts with 480 prior diagnostics: 477 skin, two teeth, one hair. Within skin, 137 have complete author-corner provenance. The existing 1e-6 native determinant gate admits 59 and holds 78. Another 340 skin triangles lack complete correspondence. No relaxed render threshold, UV bake, geometry, source albedo, weights, material-role change, or replacement art. Thus 421 LOD0 diagnostics and all lower LOD records are outside scope.
- The sidecar contains only source face indices plus six authored float32 optical coordinates per face (1,664 bytes), paired with the exact pinned baseline. The probe rejects invalid format, duplicate/out-of-range indices, ineligible slots/records, non-finite or non-round-tripping coordinates and truncated/trailing data. The ZIP contains a source patch fixture, not game binary or character meshes.

## Native tests
| Camera | Admitted pixels visible | RGB changed vs old projection | RGB changed vs packed, on admitted pixels |
|---|---:|---:|---:|
| Front head | 19 | 16 | 7 |
| Ear | 89 | 77 | 64 |
| Hand A | 96 | 76 | 55 |
| Hand B | 76 | 59 | 31 |
| Total across views | 280 | 228 | 157 |

The largest channel difference is 4/255. Exact same image outside independently rendered admitted-face visibility, same depth everywhere, exact repeat output, and exact output with TexMat/Luminar disabled. Both lower LOD images are exact old/result matches. Skin uses its established two-layer stack; no new pages. Eight malformed test inputs were rejected. The preview shows actual native 1280×720 raster crops and explicitly recoloured difference masks.

## Reproduction and open work
Run bash reproduce.sh in a writable review folder with Python 3, NumPy, Pillow, C++17/zlib and existing archives. Set H09_CHARACTER_ROOT (Character 0.2 sources and native archive), H09_MERGE_ROOT (merged/base renderer sources and H09 bank), and H09_PIPELINE_ROOT (Character 0.1 audit reader) if not using the historical host. The script regenerates the sidecar and reruns native layer-use, pixel parity and rejection fixtures. No default toggle changes, game scene activation, console validation, or production admission. For the 340 unresolved skin faces, obtain exact pre-decimation corner lineage from the source cook rather than falling back to guessed projection.

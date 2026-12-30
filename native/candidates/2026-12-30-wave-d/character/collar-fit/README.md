# H03 Leon — SOL Wave05 collar-fit candidate

Original input: TEEF-H03-Leon-Rebuilt.blend in character rebuild 0.2, exact SHA256 dfec584caa2b6176702440f8ccc08c2624499085fee6468f6aaef2e15cad9778. The visible jagged neck/front collar line and rear fabric tab remain HOLD. This is a conservative geometry/clearance improvement, **not a resolved visual seam**.

The original skin and wardrobe were inspected independently. Source skin/hood and rib-binding overlap candidates are concentrated around the neck and collar, with remaining shoulder and wrist/other overlaps. At LOD0 the jersey underlayer had zero detected skin intersection despite the visible jagged line, making a blind underlayer change inappropriate. The correction uses a bounded nearest-normal clearance gradient on local garment positions, region x absolute <0.15m, z 1.405–1.56m, and a taper at boundaries with adjacency smoothing. It does not edit skin, source texture/UV mappings, weight map, garment topology or material graph. Owing to remaining deep intersections and uncertain trim correspondence, the separate binding was retained untouched.

Actual saved candidate, independently reopened, has 710 changed coordinates (507 LOD0 outfit, 146 LOD1 outfit, 57 LOD1 underlayer); maximum delta 17.10mm. All other coordinates in 48 mesh objects/18,408 vertices are exact, both UV maps, mesh topology, vertex weights and source identity attributes exact, packed image bytes match for all packed images and material-node signatures unchanged. Original third-party asset provenance and licence stay on the source master; no relicensing or new source third-party assets. Original source does not get overwritten.

Seven ordinary poses (idle, walk, run, sit, right reach, left reach, shoulder twist), all three LODs, 128,856 vertex evaluations per version. BVH overlap candidates:
* LOD0 aggregate 2721→2355; fixed source-defined collar subset 2021→1647.
* LOD1 aggregate 2284→1713; collar subset 1475→945.
* LOD2 exact (1523 total, 760 collar): coarse revision rejected because it increased some pose-pair counts.
* Neutral LOD0 387→337 global/287→236 collar; LOD1 308→214 global/208→124 collar. LOD0 and LOD1 improvement in all seven poses; LOD2 unchanged.
* Highest p99 evaluated edge stretch across all fixtures remains 1.774155×. This is an existing broad rig/cloth quality issue, not qualification. Overlap candidates are not contact depth/pressure or signed intersection volume.

An alternate rim extension, evaluated separately, increased LOD0 jersey overlap from 0 to 47 and LOD1 from 30 to 57 in rest and was rejected (not delivered). Existing 43 slot rig has shared body and no independently weighted neck joints. Separate head/neck rotation and cloth clearance for such a driver remain HOLD.

Fresh actual Cycles front/rear/reach comparisons reveal small hood shape changes, but the jagged front collar/skin transition and rear central fabric tab remain visible. It would be wrong to call the visual revision a pass. Resolving the seam probably requires region-specific seam topology and layer correspondence rather than another blind scalar displacement. Existing geometry/texture correspondence should remain retained. This artifact is Blender-only; no native Luminar, title install, collision or PS4 claim.

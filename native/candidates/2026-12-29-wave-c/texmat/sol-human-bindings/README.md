# SOL Wave 03 — six source-bound pedestrian surface stacks (staged HOLD)

The exact deployed Hackney web actor streams used one fallback role (96), despite each source THUMV003 surface having a named material and UVs. This independent adapter recovers those source bindings without replacing the six donor meshes or altering the world.

- **Exact scope:** deployed commit ade61e58337753ee64cee575e8be8511cc8e83da, game.js SHA-256 8634af251b9639e7855d2d0b6531152175728182dc3ce9b803e12fea14390837; optional P0 source variant SHA c63b8498bd6859f5f2f33158c8ab7d906d4f83eed3ce483a8823029f3844614f. No live update.
- **Source identity:** independently decoded the six exact THUMV003 LOD index 2 masters, re-evaluated positions, geometry compaction, per-face atlas lookup and RGB, and got **byte equality for all six original streams**. The source already filtered 12 zero/small-area geometric faces before packing. Six source meshes total 9,019 faces. Six optional paired vertex bindings use source UVs and 16 historical semantic roles. Native determinant cutoff holds **22 near-degenerate UV faces**, so **8,997** are eligible. No appearance guessed from flat colour.
- **Optical data:** actual archived Frame human TexMat tables supply both layers, weights, scale/axis flags and original swatches/mips. Fabric 68, metal 67, and rubber 71 are exact native cooked RGBA channel bytes; compact surface-skin, fibre, smooth art swatch mip samples are nearest-replicated for a 64×64, six-layer array. This conserves each cooked texel, not a new geometry/material bake. Runtime GLSL adapts native bounded modulation to existing site lighting in source UV space. Basis and view/light evaluation are browser derivatives/existing lamps, not numerical native Frame equivalence. No new emitted light, alpha, per-pixel colour atlas or physics. Skin swatch is entirely artistic.
- **Isolation:** only opt in with `?humanTexMat=sol-v3`; no flag compiles the original shader strings and performs no additional fetch. The patch uses attr 3 and texture unit 6. Source SHA, decoded mesh and both supplement digests are pinned. Missing, corrupt, unavailable digest, unsupported shader or unrecognized owner keeps ordinary output. Unknown source binds nothing. Nonhumans do not have attr 3, no original bank page is touched. Original files remain unchanged; rollback is remove query/supplement.
- **Offscreen GPU API evidence:** six original actors × two fixed camera angles at 512×512, Mesa GLES3 surfaceless via llvmpipe, exact web GLSL variants, controlled shader inputs. 416,315 RGB pixels changed of 504,352 covered, all within actual character mask. Repeat, original vs patched off, unrelated original vehicle, unbound actor, background and RGB-encoded depth exact. See egl-receipt.json. No browser/GPU hardware/full title/console qualification.
- **Visual HOLD:** this is a bounded optical correction to the existing deliberately low-detail static forms. Distant faceting, garments, body segmentation, texture atlas resolution and movement remain as shipped, and the modifier is subtle in many views.

## Reproduce without altering the source checkout

Run from package root with `WEB` exact original dist, `P0` optional staged dist, `NATIVE` archived SOL native merge dependencies. Set paths to the exact audited inputs. The six original THUM files are used for provenance verification only, not bundled with this patch. No external downloads.

```bash
g++ -pipe -std=c++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$NATIVE/merged" -I"$NATIVE/base" cook.cpp -lz -o cook
./cook "$NATIVE/source-assets/native-bank.bin" human-bank.raw native-stacks.json
python bind.py "$NATIVE/source-assets/humans" "$WEB" dist/assets
python patch.py "$WEB/game.js" dist/game.js --diff sol-human-deployed.patch
python patch.py "$P0/game.js" p0/game.js --diff sol-human-p0.patch
node extract.mjs dist/game.js "$WEB/game.js" shader-programs.json
node extract.mjs p0/game.js "$P0/game.js" shader-programs-p0.json
python egl-render.py "$WEB"
```

The builder also accepts exact vehicle-roster + vehicle TexMat source, before or after the established P0 staging. Re-run `patch.py` over the chosen combined source into `combined/deployed/game.js` and `combined/p0/game.js`. No dependency bytes from those two independent patches are duplicated here; combined execution harness accepts original dist, P0 dist, vehicle supplement, and roster module paths as positional arguments. Run `node --experimental-vm-modules --expose-gc verify.mjs "$WEB" "$P0" "$VEHICLE_SUPPLEMENT" "$ROSTER_MODULE"`, then `python egl-compile-all.py combined-deployed-shader-programs.json combined-p0-shader-programs.json`.

`dist/assets` here contains only the two new supplements. A staging operator must add both to a separately verified local candidate dist, and merge/apply the relevant diff. Not deployed or qualified for production.

The actual entrypoint also ran three RAF frames per fixture in instrumented Node JS: source load order, shader strings, GL calls, actor counts and seed unchanged with opt-out; all six bindings upload when on; corrupted source mesh scoped to one owner; corrupted/missing supplement and unavailable digest fail closed. Both composed versions retain 2,405 human / 966 vehicle / 346 flora / 12 fauna placements and five held-policy vehicle donor types; all seven actual composed GLES programs linked. Instrumented runtime calls are not browser evidence.

# TEEF: Junction cast 01
Ten fully editable, independently weighted adult character masters for the Hackney Central demo. They share an anatomically authored base topology and skeleton, not the retired primitive/scan-bank renderer. These are fictional parametric people, not individual full-body scans. No Westminster/Hackney resident or player photo was used. The topological budget is a character-art iteration, not certification of commercial AAA or state-of-the-art quality.

## Open and pose
Open H01.blend – H10.blend individually in Blender 4.3+. Each character is metric, local +Z up / –Y forward, in relaxed A rest pose. Sole of the **unshod reference body** is z=0; shoe sole height can differ slightly. Eight weighted render meshes per file: skin, outfit, shoes, hair, eyes, eyebrows, lashes and teeth. All 163 MakeHuman hm08 hierarchy bones have their own authored landmark rest positions. Visible skin under clothing has been removed using the clothes' supplied delete-verts mask to reduce breakthrough. Source topology and full-body morphs can regenerate the covered skin if another outfit is required. Shape stature, facial/age blends, body mass, muscle targets and local eyelid fitting are authored in franchise.py. Skin textures are 2K; clothing, hair and shoes retain separate UVs with packed colour, alpha and normal maps where available.

## Source and license
* [MakeHuman core](https://github.com/makehumancommunity/makehuman/tree/a8bc2d54ff0ac92e78ff71431b1023eda42bf482). Bodies, default joint definitions/weights, high-poly conforming eyes, adult macro/individual morphs and eye pigment map. [Code/asset license clarification](https://github.com/makehumancommunity/makehuman/blob/a8bc2d54ff0ac92e78ff71431b1023eda42bf482/LICENSE.md): core art independently CC0; these are not redistributions of the MakeHuman application.
* [Official CC0 system asset pack](https://static.makehumancommunity.org/assets/assetpacks/makehuman_system_assets.html). Source ZIP SHA-256 b542127a8e25547c7c29c19f2d1d2adb9a664c80396ecd694095dbc8028a0107. Outfit, footwear, coiffure, lashes/brows, teeth and skin choices listed per identity. Six UV designs alter stock jerseys to original unbranded colourways while retaining original seams, folds, wear and texture. The other garments retain source designs.
* No external image links or unpacked character textures are required by the deliverable Blender files. There is no claim of scan-level skin, muscle simulation, custom couture, bespoke hair-strand grooms, individual mocap or facial performance capture. The static previews are actual Cycles renders of these assets, not generated concept art.

## Interpreting measurements and tests
Metric stature uses the unmasked underlying unshod skin before dressing; left shoulder joint to right shoulder joint is not caliper-measured bideltoid breadth. The superior temporal band is mesh width across skin vertices in the 25–47% region between eye joint and crown. The wider ear-inclusive envelope extends down to 5%; neither metric imitates a clinical craniometer. Hand length is the line from the wrist bone head to the middle finger distal bone tip in rest pose. Knee is the left lowerleg01 head. These are fit/check quantities, not a UK population survey or proof that any particular person has these dimensions. A comparison source is the [NASA anthropometry design reference](https://ntrs.nasa.gov/api/citations/20000032160/downloads/20000032160.pdf#page=27); the roster was **not** sampled from that dataset.
QA.json is a second-process load of each destination .blend, not a generator self-report: checks armature links, normalized weights, skin groups, loop UV count, packed maps, finite coordinates, source triangles and measured forearm deformations. Native PS4 admission/performance and native texture/rig reduction are separate checks reported by the game integrator.

## Offline reconstruction from the source archive
The source ZIP includes the 209 exact input files needed after texture adaptation, with no network download and no copy of the exported .blend files. On Linux from the extracted folder:
```
mkdir -p models proof
blender -b -t 2 --python-exit-code 1 -P franchise.py -- 1 2 3 4 5 6 7 8 9 10
blender -b -t 2 --python-exit-code 1 -P verify-models.py
blender -b -t 4 --python-exit-code 1 -P proof_render.py -- body 1 2 3 4 5 6 7 8 9 10
```
Blender 4.3.2 was used to build and verify the delivered masters. PNG/JPEGs are packed into the .blend files. QA.json lists exact hashes of the delivered files; rebuilt Blender containers need not be byte-identical. Verify the regenerated geometry/weight/UV counts and texture fingerprints instead.

**Visual limitations:** the hair uses textured cards, not a strand groom. At close range the calf of H02's stock boots intersects the tight jeans in small patches; a separate render with footwear hidden isolates that intersection. Some reusable assets share topology or shoes. A showroom portrait is not proof of native animation, LOD, shadows or on-console performance.

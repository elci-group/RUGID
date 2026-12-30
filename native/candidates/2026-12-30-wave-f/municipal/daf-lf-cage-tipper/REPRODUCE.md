# Reproduce the comparison vehicle (Linux host)

Open the included TEEF-DAF-LF-Caged-Tipper.blend with Blender 4.3.2. Materials and the rig are embedded, no reference photographs needed. Distinct names begin 01 (tip hinge), 02 (barn-door hinges), 03 (tail-lift linkage), 04 (platform pitch); wheels have separate hub origins. See pose.py for a working pose setter; call setpose from Blender's Python environment after opening the model for ram endpoint and link/blade coupling. Examples, degrees: (0,0,0,0) parked; (29,0,0,0) tipped; (0,95,77,90) rear open, platform deployed. Unfold before lowering; lower before opening gates. These are illustrative game-object mechanisms, not manufacturer operating instructions.

The native binary mesh streams are included to permit review independently from Blender. The archive contains source code and checksums, not the full historical engine. With the exact external headers and bank listed in native-dependencies.json, build the native probe:

    g++ -std=c++17 -O2 -pthread -I<headers> probe.cpp -lz -o probe

Set bank source in cook.py to the pinned pristine reference bank path if necessary. Then run:

    python run-native.py
    python independent.py

Python 3, NumPy and Pillow are required. The tests reject a corrupted bank, check depth equality, save actual ON screenshots, and require pixel-identical OFF/ON repeat of all four views. To prove the source geometry from Blender rather than the supplied compressed meshes:

    blender -b TEEF-DAF-LF-Caged-Tipper.blend -t 2 --python-exit-code 1 -P export-and-pose-qa.py

The suite opens the accepted editable mesh itself and emits new streams for all three poses, stable triangle IDs and named-pair broadphase/BVH tests. For a new editable master use build.py followed by fix-source.py. Re-saving .blend may change Blender file metadata: prove evaluated geometry and role identities instead of assuming binary identity. For the studio views run Blender with the accepted master and review.py. These are offline Cycles, not screenshots of the live game. Independent coordinates and the image checks are not an independent manufacturer survey.

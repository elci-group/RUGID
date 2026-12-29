# SOL — native human TexMat layered material binding 0.1 (host HOLD)

Actual THUMV003 native source (H01–H10), exact previous RUGID Frame/teef_human::draw and existing 75-page TexMat bank. Candidate patch adds an explicit material registry, constructed opaque art surface layers and per-role counters without changing donor geometry, source atlas, source UV, alpha cutout threshold, rig, motion or collider behavior. No original source files altered. These are artist-authored optical response priors, not measured biological properties, medicine, material durability or certified protective clothing. No injury simulation and no claim of real hidden anatomy. No live TEEF, GPU or PS4 qualification.

## What actually changes

- All 133 named face-used source material slots map to 16 exact semantic surface roles: skin, hair, brow, lash, eye, tooth, outfit (combined donor garment), lower, shoes, underlayer, knit, trim, zip, headcover, webbing and bag. Unknown material names, missing exact cooked bank pages or source-bank failure reject admission. Role IDs are derived from donor source material names, not observer position.
- Source THUM RGBA remains the visible colour/alpha layer. The original cutout alpha test happens **before** any new material contribution. The layer stack then applies two separately sampled, perspective-footprint-filtered microstructure fields (top and carrier, with distinct orientation/scale and bounded modulation) to the already-established source contribution. They do not introduce a second light, alter silhouette, change depth or replace albedo. No camera or light-source lookup affects material identity.
- Generic native TXMAT1 pages 68 fabric, 67 metal, 71 rubber are clearly tagged art proxies where appropriate; source mixed shoe material remains a combined-role approximation. The outer-skin swatch is the pre-existing artificial cooked surface swatch 0, not other internal layers or measured tissue. Two new procedural art-only cooked normal/roughness/AO microstructures (fibre and smooth, 2x341 RGBA-style texels = 2,728 bytes) serve hair/brow/lash and generic smooth optical roles. Transparent hair cards retain the original source cutouts; eye and tooth are opaque smooth art treatment, not corneal/refraction or enamel calibration.
- Stock non-atlas source slots previously submitted as SOLID now receive stable draw-only source identity while enabled. The old caster ID is retained. Opt-out restores the original draw slot and code path. No extra geometry.
- Per-band independent role-write and layer-read counters distinguish actual human surfaces from scene/ground TexMat totals. 136 bands cover up to the existing 2160-pixel native height at 16 scanlines/band. New 2×136×16×8-byte counters total 34,816 bytes, plus 2,560-byte material registry and 2,728-byte static art microstructure (existing TexMat bank never copied or altered).

## Verified native evidence

- 10 actual approved source humans, eleven native 1280x720 render views (ten full body views and H10 close). Each compares the original unmodified historical renderer executable, candidate OFF, candidate ON and then candidate OFF again. Original vs candidate OFF raw RGB/depth/geometry FNV logs were byte-identical for every view; all ON positions/UV/color geometry hash and exact floating depth vector matched OFF. All changed pixels have actual human geometry depth; no background changes, alpha/depth coverage exact. No manual colour substitution. 42,628–72,179 changed geometry pixels per actual view, 583,404 total across eleven views (not unique across frames).
- Separate 16 native material-ID diagnostic panels: actual source triangle UV sample centres or non-atlas tint role, all sixteen roles read actual native stacks and record two layer reads per accepted raster sample. These panels are controlled material cards, not additional human bodies. 197,299 changed pixels, exact geometry/depth.
- All 133 registry slots accounted for; aggregate 1,226,692 accepted role raster writes and 2,453,384 layer reads (ten full/one close views plus material cards, overdraw included). Two complete runs produce byte-identical report. Truncated/invalid bank rejected; stock renderer remains available.
- Standalone exact-source numerical unit O2/UBSan logs byte-identical: 40,960 cooked sample/response checks, 3 malformed-input rejects, 16 roles and 133 slots. Full Frame UBSan was not run; only the new role/material kernel was sanitized.
- Preview is same native viewport crop of H10 OFF and ON; differences are deliberately subtle to retain the source appearance. Source raw full-view RGB SHA-256 OFF 1f9584c90183d2c842fd924bce0886ea6f34ba9fe623342990ceb0a6e18a8fbf ON ce59f13318df87c6a092608735da28e39a5ca4cc625e8e94f796029e112da57d. Source frame is native 720p, not upscaled. Source model imperfections are preserved; no SOTA cosmetic upgrade claimed.

## Reproduction / integration

Recover exact existing historical source headers, THUMV003 source bank and exact native-bank.bin matching source-pins.sha256. The source and asset files themselves are not duplicated; source rights/credits remain in the prior project pack. Use C++17 and zlib. In this package directory:

  python3 patch.py /path/to/original/headers patched
  cp human-texmat.hpp patched/
  g++ -pipe -std=c++17 -O2 -pthread -I/path/to/original/headers test.cpp -lz -o base
  g++ -pipe -std=c++17 -O2 -pthread -DCANDIDATE -Ipatched -I/path/to/original/headers test.cpp -lz -o candidate
  export TEEF_HUMAN_BANK=/path/to/THUM-assets TEEF_TEXMAT=1 TEEF_TEXMAT_BANK=/path/to/native-bank.bin
  ./base >base.log 2>&1
  ./candidate >candidate.log 2>&1
  ./candidate >repeat.log 2>&1
  cmp candidate.log repeat.log
  diff <(grep '^H.*-off tris=' base.log) <(grep '^H.*-off tris=' candidate.log)
  g++ -pipe -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all -I/path/to/original/headers unit.cpp -lz -o unit-san
  ./unit-san

The host explicitly calls enableHumanTexmat(true) only after source and TXMAT1 bank admission, and can call false for exact legacy path. Production must retain material counters and bind new uniform masters to their exact role source once cooked, so the 123 previously audited separately authored clothing variants do not automatically inherit native garment admission. Optical calibration, arbitrary transparent layers, full calibrated material optics, native artist-specific garment cook and active game/PS4 integration remain HOLD. Fixture uses actual native human draw and controlled regional source field; no claim of whole-scene rear optics, contact dynamics, fluid/biological fidelity or physical textile certification.

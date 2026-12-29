# Piccadilly 2026: refined statue + screen
Astra XHigh independent Fountain rebuild, Astra Medium independent Lights revision, root merged native qualification. Isolated editable model candidate, not a live map install, surveyed cast, or completed SOTA city block.

## Evidence and changes
* Screen is the operator's one continuous 44.62 × 17.56 m LED screen, nominal 5490×2160 physical raster; developed mesh width measured independently 44.619552m, vertical span17.56m. Six logical advertising cells of quarter/quarter/half top and half/quarter/quarter bottom from the operator's through-2026 specifications, not six physical screens; estimated curved alignment from operator street-level photo, not a precise surveyed radius. Original animated ads and 90s/4s rotation generator. Source: https://oceanoutdoor.s3.eu-west-2.amazonaws.com/website/wp-content/uploads/2024/04/Piccadilly-Lights-Production-Specs-Apr-2024.pdf
* Shaftesbury Memorial: independent anatomy-driven modelling from historical photographs and historic record of four steps and nominal 36 feet total height; 288 editable mesh groups/82,620 triangles. Granite, aged bronze, cast aluminium TexMat; fine ornament, exact current dimensions, face and feather carving remain approximations. See nested source notes and independent validation. The old 1,428 triangles are wholly replaced.
* The merge has 90,520 triangles and preserves all 6,428 unrelated original triangle records byte for byte, 75 other cooked material pages unchanged; no degenerate replacement triangles. Original owner at local (12,0,9). No full-city facade improvements claimed.

## Native RUGID CPU/Luminar
Native direct-light vs ambient and complete OFF prove actual source-derived lighting; the exact screen-frame 0/19 comparison (board package) changes 14,248 of 20,000 sampled receiver pixels, max4 channel levels. This is a screening test, not measured LED photometry. Offline native source geometry + crowd and car meshes included 96 submitted human actor sources and 8 visible MINI vehicle sources in main camera, not thousands of rendered people or gameplay. High-resolution still takes actual 5490×2160 source raster; staged dynamic film 896×352. See logs. Studio sculpture view is a separate Blender-only inspection, not Luminar.

## Reproduce
Extract nested board source ZIP alongside this master; copy its creative.mp4, LED-master-5490x2160.png and ad00..47.jpg (generate using the included creative_patchwork.py if not present) next to main blend and runner. Main master includes all imported statue meshes. Native stack requires the existing pinned historical RUGID district headers, crowds and fleetdraw/human sources, MINI donor and assets. The included merge.py and combine-blend.py are original environment-path regeneration scripts and can be repointed to corresponding unpacked files. Native runner/master launcher uses original MINI loaded via memfd; see source paths. Build with the inherited paths:
```
g++ -std=gnu++17 -O2 -pthread -ffunction-sections -fdata-sections -Wl,--gc-sections -I"$N" -I"$N/headers" -I"$C" -I"$V" -DWITH_PEOPLE -DWITH_CARS runner.cpp -lz -o runner-master
UHD=1 LED_MASTER=1 python launch-master.py 1
```
The high-quality studio viewport and native engine have different shading. Legacy RUGID terrain-native TRI path computes per-face shading; sculptural smooth shading and polished cast material response are not yet equivalent in the runtime. PS4 and live install HOLD.

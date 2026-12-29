# Astral × Luminar: Native celestial source-isolation proof
Incremental fixed-camera native RUGID test of the already delivered Piccadilly 24-hour candidate. Does not change its scene, cycle, astronomy or asset data and does not re-render the 24-hour clip. Static scene receiver direct celestial terms are isolated from atmosphere, LED transport, wet optical effect, actor/signal state and headlights.

## Method and exact source locks
- Actual original 90,520-triangle source, existing DLT patch graph with original LED five-bounce configuration, exact directional scene BVH and existing TexMat bank. Same DE441/ERFA topocentric observer and 28 Dec 2026 day as the predecessor. No exposure boost, light source duplication, changed wetness, fake solar direction in the real-time runs, or simulated source image pasted onto the rendered result. 
- For each matched OFF/ON pair and independent OFF repeat, all celestial geometry/sky, time, LED state, camera, receiver exposure/ambient, the other celestial source and actor geometry are unchanged. The actual occlusion calculation is evaluated independently in all runs even when its contribution flag is OFF, so independently computed ray classifications can be proved identical between OFF and ON.
- The previous cycle's unoccluded actor-only solar tint is held at zero in ALL comparison branches; only the existing scene DLT celestial receiver's source contribution is toggled. Actor geometry, material shading from retained lights and headlight states remain frozen. This is not evidence of full actor solar shadows.
- Solar direct direction and intensity from the original actual 10:00 and 14:00 DE441 observations. Night lunar direct uses the original 04:00 actual Moon and original unmodified lux-to-display scale. Both direct terms independent: during the solar pairs Moon stays exactly unchanged (present at 10:00, below horizon at 14:00); during lunar pairs Sun stays below the horizon and zero.
- The additional labelled direction-only counterfactual locks EVERYTHING at 10:00, including source spectral radiance / ambient / exposure / astronomy-rendered sky; it substitutes only the 14:00 real solar vector into the scene directional receiver. This is an engineering isolation of direction/occlusion, not a claim that the 10:00 sky has the 14:00 solar position.
- The additional visible Moon camera points up a real 04:00 direction; the same actual lunar angular radius/phase is used by Astral. Raw sky lunar-disc writes and post-depth unoccluded spherical-disc pixel samples are counted. No overlaid moon, invented size or moved time.

## Actual native results (1280×720)
| Pair | Direct receiver BVH rays | Blocked | Lit | Changed native RGB pixels | Max channel delta |
|---|---:|---:|---:|---:|---:|
| 10:00 solar | 524 | 142 | 382 | 242,053 | 35 |
| 14:00 solar | 533 | 139 | 394 | 246,829 | 36 |
| 04:00 lunar | 533 | 104 | 429 | 254,039 | 3 |
| 10:00 with 14:00 direction only | 533 | 139 | 394 | 246,736 | 35 |
| 04:00 moon-visible view | 533 | 104 | 429 | 30,019 | 3 |

Solar 10:00 altitude 10.565116°, direct normal solar lux proxy45280.51; 14:00 altitude10.872542°, 46570.94 lux proxy. Lunar 04:00 altitude47.045879°, illuminated fraction77.1354%, original direct-normal proxy0.134920325lux. Sun altitude −36.822384° at 04:00; solar direct0.

Verified independently **identical actual native depth buffers, submitted projected geometry hashes, rendered sky hashes, emissive/wet masks, actor snapshots, native TexMat/DLT writes, independently calculated ray counters and reflection-ray counts in every matched OFF→ON→OFF comparison.** OFF repeat RGB and pre-effects RGB bit-exact. No changed sky or emissive source pixels; direct scene changes are depth-covered receivers. Main fixed camera 671,967 covered geometry pixels, 14 held vehicles/72 native people/723,046 submitted triangles. 10:00 native TexMat1,465,278, DLT1,149,960, car315,318 writes in all branches; 04:00 night main frame TexMat1,465,132, DLT1,149,960, car315,172 writes. Counts are raster writes, not unique pixel counts.

Direction-only: 15 actual blocked↔unblocked receiver patch flips, 226 incidence/visibility classification changes, 184,708 final image pixel changes and 40,375 direct-response mask differences **against an OFF image that remains byte-exact between both directions**. Same geometry depth. Patch classification includes non-incident surfaces and excluded back-facing rays.

Moon-visible second camera produced 49 raw lunar sky-disc writes and 38 unoccluded actual angular disc-centre samples, IDENTICAL both flag states; 13 frozen vehicles/72 people, 95,939 geometry pixels, 638,418 submitted triangles. Geometry receives subtle lunar direct differences with visually unchanged Moon. 
The raw PPM files were independently compared by compose-proof.py and pinned in pixel-audit.json/raw-ppm.sha256. JPEG review shows original unboosted pair frames; *only the third difference-map column is amplified* ×5 for solar and ×64 for lunar to make differences legible. Difference column is not a rendered exposure. 

## Reproduction
No original catalogue, ephemeris, vehicle or scene assets redistributed. Prior scene and catalogue license restrictions preserved (private research candidate). Source pins reference original existing project under /tmp/picc-cycle. Use run.sh with paths to original extracted Piccadilly cycle folder, original fullstack source headers and original ERFA2.0.1 compiled lib. The provided isolate.cpp retains exact original cycle prefix through receiver-stencil/LED graph setup and replaces only the original animated tail with isolate-tail.inc. G++/zlib, original ERFA library and Python Pillow/NumPy required; raw intermediate proof frames stored under /dev/shm. The executable is not distributed as a separate production title.

## HOLD
Host native CPU qualification only; additive diffuse directional receiver term and original approximate photometric/display transfer, not calibrated lux measurement, complete day/night spectral rendering, full dynamic actor solar/lunar shadowing, complete reflection/sun-scattering transport, GPU/PS4 real-time or whole-map title release. Directional actual sun/moon rays are valid within existing static scene BVH, not real world geographic occlusion survey.

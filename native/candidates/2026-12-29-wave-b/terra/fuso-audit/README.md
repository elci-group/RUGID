# TEEF / Terra — Fuso Rosa source-scale closure (HOLD for OEM vehicle)

**Outcome:** the source-unit/frame and historical native display mapping are now verified. The actual CARLA/Isaac USD donor's own geometry metadata is oversized and differently proportioned relative to both examined published Fuso Rosa specifications. This is **not** a TEEF cm/metre or uniform import-scale bug. It is not possible to determine whether the donor's proportion discrepancy originated in original CARLA art or the USD conversion without another independently qualified original asset. No OEM model year/trim/market identity or mechanical parameter is established by a model name.

## Actual source identity, provenance and results

The three small, exact wrapper files here are the previously omitted companion files of the same four CARLA 0.9.16 USD assets used by this TEEF donor. Retrieved 29 December 2026 from [jerry73204/carla-0.9.16-isaac-usd](https://huggingface.co/datasets/jerry73204/carla-0.9.16-isaac-usd), under `vehicles/vehicle.mitsubishi.fusorosa/`. File receipts in SHA256SUMS. The complete 80,993-byte `vehicles/vehicles.json` metadata payload was also retrieved; one original Fuso row and the full-payload SHA-256 are retained in vehicle-source-receipt.json. The dataset card attributes the CARLA assets to the CARLA team under CC BY 4.0; the export is by jerry73204. Trademarks are excluded from that licence. These three source wrappers are copied unmodified; this analysis, tests and extracted row are separate files. No OEM PDF page or asset texture is redistributed.

The companion USD names metres (unit 1), Z up, X forward and Y left. Its authored CARLA bbox and render bounds agree to its published rounding with the pre-existing direct mesh extraction, whose SHA and four constituent original USD hashes are independently checked. Source wheel pivots are identified in both metadata files. Four wheel groups match named raw vertex ranges; model-space bbox midpoints and joint positions are separately recorded instead of asserted identical.

| Metric | Source | Historical native traffic display |
|---|---:|---:|
| Length | 10.272684574 m | 7.000000 m |
| Width full visible bbox | 3.944151878 m | 2.687619 m |
| Height | 4.252848268 m | 2.897971 m |
| Wheelbase | 5.6301 m | 3.836456 m |
| Front pivot track | 2.6166 m | 1.783000 m |
| Rear pivot track | 2.2394 m | 1.525969 m |

The existing native file is a length-based uniform game-display proxy, matching the historical formula **7 / 10.272684574127197 = 0.6814187615212302**. Its coordinates result from subtracting source x/y bounds midpoints and z floor, then mapping native X/Y/Z = source centered X/Z/-Y and applying the one factor. The test compares all 135,543 triangles in exact order: 1,219,887 XYZ and 813,258 UV float values, exactly bitwise, including UV ordering. CRC and SHA match the original compressed native file. No geometry new, changed or emitted.

## Why not rescale to a real Rosa?

Comparators: [Australian SWB 22-seat Deluxe BE741GRMDFAA/FAB](https://www.fuso.com.au/contentassets/c0dabe06d34e493c9de120d775e26223/rosa_22_deluxe.pdf#page=4), and [Australian LWB 25-seat Standard BE741JRMBFAA/FAB](https://www.fuso.com.au/contentassets/119ded9fadd842089ba58e2d5182728c/rosa_25_standard.pdf#page=4). Manufacturer dimension tables reviewed directly; these are comparison variants **not** confirmed as the donor. Five necessary comparable dimensions used: overall length, height, wheelbase and both pivot tracks. Source full width is a visible bbox (may include mirrors); actual OEM width excludes mirrors, so not used in the decisive test. Nominal tyre formula from [manufacturer 205/85R16 size](https://www.fuso.com.au/news/new-fuso-rosa-protects-precious-cargo-with-class-leading-safety/) is also excluded from the decisive test, as it is not the loaded rolling radius.

| Comparator | L / H / WB / front track / rear track (m) | Best possible uniform-scale maximum relative dimensional error |
|---|---|---:|
| SWB 22 | 6.990 / 2.755 / 3.995 / 1.665 / 1.505 | 5.442966% |
| LWB 25 | 7.730 / 2.755 / 4.550 / 1.655 / 1.495 | 12.192774% |

Illustrative fit acceptance is 2% relative per dimension (an engineering screening criterion, not claimed OEM manufacturing tolerance). For each reference/source ratio q, permissible scale is [0.98 q, 1.02 q]. The intervals fail to overlap in both cases. Even optimizing the single scale for the maximum absolute relative dimensional error, the exact minimax solution is 2 min(q) max(q) / [min(q)+max(q)], with error [max(q)-min(q)]/[max(q)+min(q)]. SWB feasible-interval lower > upper (0.695387 > 0.649048); LWB lower > upper (0.791993 > 0.645150). Geometry cannot justify the true vehicle handling profile. A body-width-only or anisotropic correction would alter wheel shape/geometry and conceal differences between wheelbase, track and height.

## Integration and reproduction

- `audit.py <original-fleet-directory> <original-source-mesh-json.gz>` reproduces exact source payload hashes, wrapper/row corroboration, decoded source bounds and exact native geometry/UV correspondence, named joint/mesh offsets and numerical comparator proof. Uses standard Python only and original files as input; no asset copies. Defaults refer to existing local source folders and can be overridden.
- `terra-dimension-gate.hpp` is an independently testable numerical geometry compatibility pre-gate, not a complete physics gate. It rejects invalid values, disjoint fit intervals, an incompatible chosen scale and unconfirmed source/variant identity. Successful numeric geometry compatibility is only necessary, never sufficient for mechanical approval.
- `g++ -std=c++17 -O2 test.cpp -o gate-test && ./gate-test`; same UBSan command with `-fsanitize=undefined -fno-sanitize-recover=all`. 240,021 deterministic assertions, identical O2/UBSan logs.

**HOLD:** absolutely no OEM mass/torque/tyre/steering binding, no OEM wheel geometry stretch, no new Blender build, no change to transparent layered master, no native asset install, no new vehicle count or SOTA credit. Preserve the old native display asset as legacy until a separate production-quality source or direct verified real vehicle model is available. Geometric donor source identification is closed; production art and actual vehicle fit are not.

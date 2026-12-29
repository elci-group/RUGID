# RUGID Submacro 0.2
**Host-native development candidate; production HOLD.** This extends the verified 0.1 source without changing the legacy checkpoint format, default numerical path, event identities or the historical render patch.

## What changed
1. A persistent 1–32 lane executor and a local tile/halo solver replace the repeated thread creation, ordered edge trees and per-face endpoint state copies on the opt-in path. The established pore-water, phase and enthalpy flux law is unchanged.
2. An optional through-thickness dry heat column retains fine thermal history even when two cells have exactly the same total energy. CPU finite-volume heat conduction and its macro event ledger are coupled at a transactional tick boundary. There is no claim to simulate individual molecules.
3. An explicitly owned TexMat coating can use the exposed sublayer rather than the average cell temperature. Two otherwise identical 720p historical frames differ in **2,650 pixels**: a front-face pulse leaves the exposed side at 27 °C; the equal rear-face pulse leaves it at 20 °C. Both cells contain 34.85 J; the macro checkpoints are identical; geometry, depth, the unbound wall and background are unchanged. This is a non-calibrated optical response for a test coating, not a real brick or paint specification.

## Validation
- Independent binary oracle: the embedded verbatim 0.1 header is compiled separately in a different namespace. All fields in 480 per-tick reports and all 480 complete byte checkpoints match for the four new lane counts 1, 2, 4 and 8. Six geometrical seam directions, mixed capacities, negative positions, replay after a mid-run restore and durable notice acknowledgement are covered.
- Budget rejection (edge, dirty, halo scratch, outbox), out-of-range event rollback and worker exception recovery leave the committed state intact; pool partition and subsequent reuse are tested.
- Original 52-tile test: 26,624 registered cells; at most 4 active tiles, zero mass and enthalpy residual, 3,318 durable notices. Legacy 120-tick worker comparison and 40-tick replay retained.
- Independent exact solution of the heat equation on an insulated slab, same elapsed dimensionless time at 8/16/32 layers: RMS error divided by the original temperature amplitude was 0.0008329, 0.0002062 and 0.00005560. Observed refinement order: 2.01, 1.89. Source and removal pulses close the integrated heat budget exactly; 40 ticks after restoring both world and sidecar match exactly, and conflicting writers and damaged sidecars are rejected.
- The pinned historical native rasterizer and 75-page material bank were rebuilt. Old wet, frost, dry and original disabled frame outputs reproduce prior evidence byte for byte. Fresh opt-in wet/frost still change 115,114/112,538 pixels; geometry and depth match, wrong owners are rejected, no unbound changes.
- Release flags and combined AddressSanitizer/UBSan tests in verify-02.sh; leak detection disabled due to traced execution environment. No ThreadSanitizer or leak qualification asserted.

## Build and rerun
```sh
sha256sum -c MANIFEST.sha256                      # before overwriting measured logs
bash verify.sh                                    # inherited oracle-path suite
bash verify-02.sh                                 # new solver, sidecar, sanitizers, timing
SOL_ROOT=/path/to/recovered/sol bash verify-native.sh   # optional renderer path
python3 tools/make-plate.py                        # optional Pillow + DejaVu Sans
```
For native proof the caller supplies the historical authorized SOL host, headers and assets identified in SOURCE-PINS.txt. The source archive contains no compiled binaries, full donor renderer, material artwork or PPM captures; exact PPM hashes, source patches, integration fixture, raw measurement CSV and logs are included. The simulation and analytic/performance tests run without SOL. See API.md for code examples, thread ownership, event semantics, memory budgeting and failure handling.

## Limits and next gate
The chart and heat coupling are opt-in, not installed in the current Teef game. No real-time title measurements, field calibration, GPU, PS4, molecular dynamics or multi-patch refinement claims. The reference column copies the World per transaction and supports only one sealed dry, homogeneous cell per coupled step. Next: a multi-column single-commit scheduler, meter/time calibration against measured material data, and target in-title memory/latency tests. Do not switch production defaults on host fixture results alone.

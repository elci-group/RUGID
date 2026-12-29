# Spindle: variable-weather flag benchmark

Linux, AMD EPYC 9V74; solver pinned to CPU 8 on a shared VM. Each test uses a 1.5 m × 1.0 m flag at 120 Hz. Each resolution has three trials, with 1,440 timed updates each. The CPU percentiles below are the median of the three per-trial percentiles, not a pooled distribution. Across-trial max is provided separately.

| Cloth grid | Vertices | Triangles | Solver heap | Median per step | P95 | P99 | Worst across trials |
|---:|---:|---:|---:|---:|---:|---:|---:|
| 25 × 17 | 425 | 768 | 141 KiB | 0.42 ms | 0.60 ms | 0.77 ms | 5.30 ms |
| 49 × 33 | 1617 | 3072 | 543 KiB | 1.97 ms | 2.50 ms | 3.07 ms | 10.73 ms |
| 73 × 49 | 3577 | 6912 | 1181 KiB | 4.85 ms | 5.98 ms | 7.51 ms | 88.89 ms |

At 49 × 33, the polyester flag weighs 168 g dry, 221 g at the end of the rain stage and 179 g after the accelerated drying fixture. Material-dependent motion was checked under identical wind: phase-end coordinates and vertex digests differ for wet polyester, dry polyester and wet cotton. The pinned edge moved exactly 0 m in all trials. Mean per-frame axial RMS error was 1.92%; the worst sampled single-edge error was 17.75%, so this is not calibrated cloth strain. The 73 × 49 run suffered worse tail times without demonstrating better strain convergence. Use 49 × 33 for this close-up and test 25 × 17 for distance or several flags.

| 49 × 33 control | Peak wetness | Mass at end of rain stage | Final corner XYZ (m) | Vertex digest |
|---|---:|---:|---|---|
| Polyester (rain) | 0.70 | 221.4 g | 1.1586, -1.1127, -0.9231 | `da1cf38ce8d5e7ae` |
| Polyester (dry control) | 0.00 | 168.0 g | 1.0822, -1.1271, -0.9643 | `ee1331371636e0c9` |
| Cotton canvas (rain) | 0.80 | 751.2 g | 1.1171, -1.3209, -0.6605 | `9d3e37cc869bfe8b` |

## Native display A/B (20 weather poses per mode)
Same geometry and camera, same pole and 12,416 triangles in the scene (3,072 flag triangles). Only lighting on the flag was toggled. CPU staging includes flag normal calculation, vertex colours and draw-packet insertion; it does not include the solver. Draw + finish is whole-scene submission/wait on llvmpipe, not physical GPU profiling.

| Run | Staging off / on, medians | ES2 draw + finish off / on, medians |
|---|---:|---:|
| Live | 0.079 / 0.367 ms | 16.48 / 17.23 ms |
| Replay | 0.085 / 0.399 ms | 18.44 / 19.07 ms |

Every pair passed matching geometry hashes and containment inside an independently drawn depth-tested flag mask (0 off-flag pixel changes). The live comparison changed 146,019–294,103 flag pixels per pose. All eight exported native live images matched the separate SPN1 replay byte-for-byte. Draw + finish varied by run and should not be treated as a LUMINAR-only cost. See the raw timing and test outputs in `evidence/`.

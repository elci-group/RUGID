# Same-host 24-tick comparison
The exact 0.1 oracle header and 0.2 source are compiled into the same optimized C++17 test executable. Host: Linux x86-64, Debian GCC 14.2.0, AMD EPYC 9V74, nine available logical CPUs. Not a console or gameplay benchmark. Each variant runs one warm-up and five measured repetitions, in seeded randomized order per round. Times include event handling, sparse planning, calculation, reduction, per-tick ledger checks and periodic acknowledgement; setup/restore, pool construction and the final checkpoint comparison are outside the timed region. No other build was launched during the final timing command by this worker. No exclusive-core pinning; ranges are not confidence intervals.

| Path | Lanes | Median (ms) | Min–max (ms) | Relative to 0.1 |
|---|---:|---:|---:|---:|
| oracle01 | 1 | 809.57 | 717.48–1062.22 | 1.00× |
| tile02 | 1 | 105.95 | 91.83–135.61 | 7.64× |
| tile02 | 2 | 126.50 | 93.76–130.52 | 6.40× |
| tile02 | 4 | 112.16 | 88.15–153.27 | 7.22× |
| tile02 | 8 | 111.27 | 86.15–138.36 | 7.28× |

Fixture: 32 tiles in 16 separated two-tile groups, 256 scheduled wetting/cooling events, 24 advancing ticks, peak 16,128 dirty cells and 43,808 faces. All 30 trial outputs, including warm-ups, were checked against one exact checkpoint. The clear gain is the new indexed scheduler, including with one lane. Lane-count differences are much smaller and do not establish general scaling. Small or scattered workloads may favor a different choice. These figures are elapsed time for the entire 24 ticks, not FPS. See proof/bench.csv for all 25 measured trials. No timing threshold is encoded as a pass condition.

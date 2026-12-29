# RUGID MRMR 0.1 | host prototype

Run ./run.sh on Linux with g++ 14 and Bash. SAN=1 BENCH=1 ./run.sh adds address and undefined behaviour checks for test.cpp and the timing sweep. Leak detection is disabled because the host tracer prevented LeakSanitizer from running. The loopback test needs local UDP sockets. No downloads or external services are needed.

## Contract

One trusted server thread advances one-dimensional bodies in metres per tick. Populate bodies and gates, call join with the complete observer list (again when positions, zones or budgets change), advance once, process validated claim requests and schedule once per tick. Each observer has one anchor. Treat IDs as stable and unique for the lifetime of the session. Use finite inputs and positive portal spacing. Clear client presentation on zone changes. An absent update does not delete the object.

A potential crossing within three ticks admits destination occupants into the urgent set. A single server decision commits the barrier outcome to affected streams. Strength is a synthetic squared speed threshold. The sweep assumes one crossing at most per step and a start away from portal planes. Real integration needs swept geometry, material response, chained crossings and a lookahead based on transport and simulation delay. A fast crossing can commit without advance warning.

Matter, light, sound and fluid flags propagate independently through a graph of bidirectional gates. Reachability is binary and instantaneous. There is no attenuation, actual light solver or line-of-sight test. A breach opens all channels. With open paths a large connected area can approach all-pairs cost.

Urgent matter within two metres or approaching within three steps bypasses the per-observer record budget. Other samples use 3, 12 or 60 tick deadlines by distance. A revision brings the deadline forward. The scheduler serves the oldest deadlines first and counts overruns. The budget is supplied by the host and remaining capacity varies with urgent demand. Deadlines are targets under overload. Cache timestamps measure emission, not network acknowledgement. Only committed events have replay support. The caller must invalidate disconnected or hidden views and bound history and cache growth before production.

## Evidence

The tests use synthetic zones. The unchanged wakefield.hpp comes from the native core in RUGID-Wakefield-TEEF-Native-V01.zip. The fixture publishes water volume into a field scalar and advances a separate vehicle while the observer is isolated. No Hackney map, PS4 executable or Rust runtime was loaded.

loopback.cpp sends two sequential observer streams over localhost UDP, deliberately withholding every fifth initial event and injecting duplicates. In-process cursor feedback requests replay of the missing suffix. This checks ordering and convergence with a live in-memory server. It does not measure internet latency, autonomous retransmission, crash recovery or connection capacity.

bench.csv gives one host run, five warmup and 60 timed steps per row. Each observer has one corresponding body, spaced 0.65 m apart in each isolated zone, including self in candidate counts. Budgets are 12 updates each. Timings include advance and scheduling, excluding socket I/O, batch destruction, rendering and game simulation. Counts are integer means. Late deferred counts are outstanding overdue records per tick and can repeat across ticks. baseline.csv predates the cache and partial sorting changes in optimization.diff. Host load varies and these are single runs. To recreate the original header in a scratch copy use patch -R mrmr.hpp < optimization.diff.

At 60 Hz the whole frame has 16.67 ms. Only the 1,000 distributed case fits at p95. Even the 10,000 distributed case misses. The 1,000 single-zone line spans roughly 649 m and leaves 827,167 overdue records per tick on average. pressure.cpp separately co-locates all 1,000 bodies at one point as a pathological test. Generating every urgent record preserves the logical rule but provides no real-time guarantee.

## Next integration gate

Replace whole-zone enumeration with swept spatial cells and shared snapshots for groups of observers. Keep claims and material changes on a sequenced reliable stream. Add interest removal messages, acknowledged baselines, bounded replay with durable snapshots and a stale-state failover. Re-run against recorded Teef positions, packet loss, asymmetric latency and equivalent full-resolution outcomes. Require zero lost committed consequences and report worst deadline misses alongside bandwidth and CPU before claiming a player limit.

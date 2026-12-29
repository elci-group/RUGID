# Integration and bounds
All paths are relative to this package. C++17, GCC 14.2, integer state, POSIX threads on the measured host. No on-line service or renderer is required for the headless kernel.

## Scheduling
```cpp
#include "rugid/submacro.hpp"
using namespace rugid_submacro;
World world;
world.addTile({0,0,0});
Pool pool(2); // includes the caller; keep alive across ticks
world.submit({1,1,{3,7,4},Kind::WaterIn,30000,20000}); // µg, mK relative to zero °C
Limits budget; budget.edges=32000; budget.dirty=12000; budget.scratchTiles=16;
auto report=world.step(pool,budget);
auto committed=world.checkpoint();
```
Only one owner may mutate a World. Headless reads occur at barriers; do not read concurrently with a writer. Independent worlds may run concurrently on separate pools. Pool::run is synchronous and rejects overlapping or nested submissions; the usage lock does not give a whole World or its transaction concurrent-writer semantics. Fewer than 128 faces use the caller only. Workers may throw: every lane finishes before the first lane-order exception is rethrown. No thread or pool pointer is stored in snapshots.

`World::step(unsigned, Limits)` and `runTo` retain the original reference solver by default. Use `step(Pool&, Limits)` to explicitly opt in. A tile is 8³ cells. Scratch allocates a 512-entry old state, signed change accumulator and marker array per actual dirty/halo tile, not per registered world tile; plus two 32-bit indexes and two 64-bit fluxes per planned face, vectors, map nodes, scratch and standard-library overhead. Empty worlds are invalid; a registered but dry idle world allocates no active slabs. A dense halo around isolated disturbances can cost more than the tree path. Scratch is per dispatch, NOT an arena retained across frames; only threads persist. Budget scratch, edges, persistent cells and unacknowledged notices to the target. Exhaustion aborts the entire tick; retry with changed limits, reduce the work domain or defer at the integration boundary, never silently drop fluxes.

The flux law, event queue/receipt IDs, macro transitions, checkpoint ABI and historical surface chart are unchanged from 0.1. A face is emitted once, with its lower geometric endpoint first. Adjacent dirty cells cannot emit the same interface twice. Faces read immutable cell states. Fixed lane intervals produce indexed flux outputs. Integer signed scatter is currently coordinator-only; sparse state, receipts and notices publish only after validation. Per-cell updates are bounded by six physically clamped faces. A 4,096-tile admission ceiling does not imply every tile fits a platform's budget. Unacknowledged notices and receipts need service; the reference set of committed event IDs is bounded but not compacted.

## Optional dry heat column
```cpp
#include "rugid/submacro_coating.hpp"
World w; Profile sealed{200000,16000000,0,0};
w.addTile({0,0,0},sealed); Pool workers(2); Key p{3,7,4};
DryColumn<16> fine(w,p,Q/8);          // r = D*dt/dx² = 1/8 per local substep
fine.advance(w,workers,1,0,8000000,1); // near-face source +8 J, event id 1
auto chart=Chart::capture(w,{0,0,0},4242,9);
bindCoating(chart,w,fine,4242,9);       // explicit chart and owner; no global tint
auto worldBytes=w.checkpoint(),columnBytes=fine.checkpoint();
auto restored=World::restore(worldBytes);
auto column=DryColumn<16>::restore(restored,p,columnBytes);
```
A sealed homogeneous dry host cell is partitioned into 2–64 equal-heat-capacity finite volumes. Dry heat capacity must be divisible by layer count. The division direction is authored thickness; layer 0 is exposed and layer N−1 is the rear. Indices do not represent lateral geometry. The conservative interior flux is trunc((E[i]−E[i+1]) r), applied equally/oppositely. No-flux ends; r must be in [0,1/2]. The sidecar can advance up to 4,096 substeps per world tick. No physical length or diffusivity is imposed: supply a tested `D`, assign cell depth and physical time, and constrain `r` for the material you intend to represent. Small discrete fluxes can stall as they fall below one µJ. No calibration, wet/phase transport in the layered model, anisotropic tensors, lateral refinement, automatic refinement or atomic/molecular dynamics.

Positive/negative external heat at one chosen face appears once in the macro event ledger. Cell state is committed only if the sublayer sum equals the macro aggregate and the coarse step succeeds. The fine coupler makes a temporary World copy to ensure atomicity, so do not instance this reference coupler once per production cell. Externally queued edits to this cell that change its aggregate fail closed; other world state continues through the normal step. The sidecar checkpoint validates dimensions, bounds, material, cell, time, sum and checksum. Application ownership must pair the two byte sequences and commit them atomically in durable storage. A checksum is accidental-corruption detection, not authentication; the small sidecar checks addressed-cell state, not a globally unique simulation ID. Wet or thermally coupled macro cells are not accepted. Timings in the performance table do not include fine columns.

The illustrative coating darkens from 21 to 26 °C by default (design values, not a measured product specification). It uses the current front layer of the named dry column and the existing TexMat diffuse receiver. The remainder of the chart and unbound geometry are unchanged; no new global light solver. Verify `tests/host.cpp` against the historical renderer before integrating any other engine revision.

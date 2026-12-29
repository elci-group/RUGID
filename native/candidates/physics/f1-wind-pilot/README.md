# LUMEN26 numerical wind-tunnel pilot

Actual two-dimensional D2Q9 BGK lattice-Boltzmann calculation against a projected mask of the final Blender master. This is a periodic pressure-gradient channel with one period of the vehicle, not a real-world open-circuit tunnel. It is a numerical geometry discrimination test only.

- Evaluated Blender frame 1: 192 visible vehicle meshes, 49,501 triangles. Excludes the stage ground and hidden internal parts.
- Source projection onto the horizontal plane: -Blender X (flow +), Blender Y. This fills the silhouette and extrudes it indefinitely; it deliberately cannot resolve underfloor, wheel gaps through height, airfoil inclination or lift.
- Coarse 240×90, fine 360×135; geometrical grid pitch 75mm and 50mm respectively. Projected areas 6.2325 and 6.305 m², relative difference ~1.16%.
- Double precision LBM, D2Q9 BGK collision; Guo body forcing maintains target domain averaged velocity 0.035 lattice units. Halfway stationary bounce-back at every link into a wall or car obstacle; periodic X, closed no-slip channel walls Y.
- Reynolds number based on 4.79007m projected length is illustrative ~37.26 in both grids, with maximum observed lattice Mach ~0.135. This is not full-scale F1 Reynolds or compressible flow, does not reproduce full differential aerodynamic loading, and is not an aerodynamic qualification.
- Actual sampled velocity fields and histories included. Centre wake/upstream (x 2.8–4.0m vs x -5.0 to -3.8m, transverse |y|<0.4m) is ~0.099 coarse and ~0.116 fine; empty control is ~1.0. At finite low-Re simulation the geometry demonstrably creates an observable wake.
- Final change across 500 steps is 0.171% coarse and 0.228% fine. Empty control change 0.619%. All fields finite and logged relative mass drift <2e-12. Not a demonstrated mathematical mesh convergence or experimentally validated result.
- Separate coarse repeat with raw momentum-budget tracking (`check`) yielded identical field bytes, max momentum closure residual 1.79e-10 lattice momentum units. Instantaneous obstacle lattice exchange exhibited parity oscillation (last 100 steps range -0.652 to +0.975, mean +0.162 lattice units; wall mean +0.142 and supplied body force +0.307) and is not a validated force coefficient; no drag/downforce numbers are promoted to RUGID.

## Reproduce

Copy the final LUMEN26 Blender file into this directory (exact checksum in mesh-receipt.json), then:

```sh
blender -b TEEF-F1-2026-LUMEN26.blend -t 1 -P extract.py
g++ -O3 -march=native -std=c++17 tunnel.cpp -o tunnel
./tunnel 240 90 18000 .06 .035 car-240.bin coarse
./tunnel 360 135 27000 .09 .035 car-360.bin fine
./tunnel 240 90 18000 .06 .035 car-240.bin empty empty
python plot.py
```

Grid masks can also be used directly; source mesh is supplied in the separate LUMEN26 Blender package. Reproduction histories now contain additional momentum-check columns and a last-100-step probe; this instrumentation does not modify collision or streaming arithmetic. No external libraries for the solver. The plotting script needs numpy and matplotlib; Blender Python needs numpy.

**Release gate: HOLD** for 3-D CFD, rotating wheels/ground plane, turbulent high-Re flow, calibrated forces, active aero validation, aerodynamic coupling into vehicle physics, mesh-convergence validation, and FIA/OEM qualification.

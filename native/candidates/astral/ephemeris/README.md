# Astral DE441 Native Observer Solver V0.1

This header-only C++17 module uses real JPL Horizons source output, not a synthesized Moon orbit. It provides a bounded airless apparent source position for Astral's Sun/Moon disk and light control. Scope: Gregorian 2024-01-01T00:00:00Z through 2032-01-01T00:00:00Z inclusive, arbitrary WGS84 geodetic observer latitude/longitude and ellipsoid height. Future coverage is an ephemeris prediction using JPL's currently known UTC/leap seconds and Earth orientation, not a guarantee about future civil time; invalid/outside-date inputs fail closed. Current UTC vs UT1 discrepancy is approximate; callers may optionally supply observed UT1 minus UTC, if available. Not a precision astronomy instrument or tide forecast.

## Runtime
```cpp
#include "astral_ephemeris.hpp"
astral::Ephemeris ep;
if (!ep.load("astral-de441-2024-2032.bin")) { /* fail closed */ }
auto o=astral::observe(ep, 1798466400.0, 51.5458, -0.0564, 25.0);
if (o.valid) {
  // east,north,up local unit axes, not RGB or engine world coordinates
  auto sun=o.sun.enu, moon=o.moon.enu;
  auto sunRadius=o.sun.angularRadiusRad, moonRadius=o.moon.angularRadiusRad;
  auto phase=o.lunarIlluminatedFraction;
}
```
The primary API returns both body's ENU direction, distance in km, angular radius in radians and lunar illuminated fraction [0,1]. Longitude is east positive, UTC input POSIX seconds; leap-second instant itself is not represented. No atmospheric refraction, local terrain obstruction, Earth shadow lunar eclipse rendering, lunar libration or polar motion. Luminar should handle twilight/atmosphere and sky visibility; radius and directions never depend on graphics visibility. Sun radius 695700 km nominal; Moon 1737.4 km as used in Horizons. Disk shading is based on Sun direction and Moon phase returned, not a baked phase texture.

### Mathematics
- 11,689 UTC grid points at 6h spacing, joint Sun/Moon table; directly fetched 4 JPL Horizons observer queries for target 10 and 301, centre geocentre 500@399, DE441 source, apparent RA/Dec of date, delta in AU, lunar illuminated percent.
- Store double-precision Cartesian apparent-of-date Sun/Moon vectors converted from RA/Dec/delta, plus source Moon fraction. Catmull-Rom interpolation with central finite-difference slopes; quadratic one-sided ghost controls at endpoints. Cartesian interpolation avoids RA wrap discontinuities.
- Convert UTC to approximate Greenwich apparent sidereal angle using mean sidereal polynomial plus four dominant equation-of-equinoxes nutation terms. Approximate UTC=UT1 unless caller supplies validated dUT1 in seconds; no EOP/polar-motion database embedded.
- Compute geodetic WGS84 ellipsoid position, subtract observer from both apparent geocentric target vectors to recover local parallax, add first-order diurnal aberration, rotate to ENU basis. Angular radius from asin(radius/range).
- Start with interpolated JPL geocentric lunar illuminated fraction and add the physical change in Sun-Moon-observer phase angle from the observer parallax. No new/full-moon snapping.
- Compact data table, no per-query allocation or network. Loader recognizes ASDE4411/version1, validates bounded size, valid distances/illumination, finite fields, and verifies FNV-1a payload integrity (not cryptographic authentication); independent SHA256 in source-manifest.json. Transactional load preserves previous table on failure.

### Evidence and acceptance
All 4 training geocentre tables + all 8 independent topocentric observer tables are retained verbatim as NASA/JPL public data, with URLs and SHA256. Horizons queries and data source documentation: https://ssd-api.jpl.nasa.gov/doc/horizons.html ; https://ssd.jpl.nasa.gov/horizons/manual.html
Four independent off-grid test observer sites: Hackney (51.5458, −0.0564, 25m), equator (0,96,0m), southern hemisphere Sydney (−33.8688,151.2093,130m), northern high-latitude (78.2232,15.6469,40m). 36 UTC samples per site, spanning 8 years with leap days, just-inside-boundary and irregular UTC. Source azimuth/elevation independent of our geocentre interpolation and topocentric conversion; both references use DE441 physical ephemeris, not an independent planetary theory.
- 144 observer instants, both bodies, 288 angular comparisons. Max Sun 0.001002deg (3.61arcsec), Moon 0.001132deg (4.08arcsec); means 0.000544 and 0.000556 respectively. Gate <0.003deg each.
- Worst lunar fractional illumination error 1.657e-6 = 0.000166 percentage points. Gate <2e-5 fraction.
- Max Sun distance disagreement <0.737km, Moon <0.801km; gates <3km. Unit norm error <=2.23e-16.
- Across all 11,687 interior source knots, max direction change from 10ms before to 10ms after knot <0.000084deg (gate <0.001deg), consistent with actual daily sky motion; no interpolation resets.
- Exact 2024 and 2032 date-boundary validity, outside rejection, corruption rejection, invalid latitudes/longitudes/elevation and polar robustness. Host GCC C++17, strict warnings, UBSan tests. Resident Ephemeris reported 654,624 bytes, binary same size. Loading incurs a temporary copy (roughly 1.3MB combined). One million observer queries host timing in test.log (not PS4, not whole-render performance).
- Numerical cross-validation PASS. No GPU or physical PS4 proof in this module. Parent responsible for native renderer integration, optical path proof, and full game's performance qualification.

## Reproduce (offline)
```
python pack.py
g++ -std=c++17 -O2 -Wall -Wextra -Werror test.cpp -o test
./test
```
The archive supplies all actual .raw/.url responses, so pack and tests can be run offline. fetch.py and fixtures_fetch.py preserve exact acquisition; do not rerun unnecessarily. NASA attribution included. Current source-derived SHA256 for binary: 6ff1e1d25bba3d6bba28ca5ad7d1d12eb13dffae8addb37eefddcc2e85cbe9a2.

### Source rights and attribution
NASA/JPL Solar System Dynamics, retrieved 2026 December 28, Horizons observer ephemeris (DE441), https://ssd.jpl.nasa.gov/horizons/ . JPL's [SSD FAQ](https://ssd.jpl.nasa.gov/faq.html) identifies its data as public domain and requests attribution and disclosure of modifications. The source rows retained are original; the binary is explicitly converted to Cartesian units and interpolated with a local solver. No NASA/JPL/Caltech endorsement, logos or third-party imagery. Acquisition consisted of four bounded geocentric queries and eight bounded independent validation queries; runtime uses a local table rather than repeated API calls.

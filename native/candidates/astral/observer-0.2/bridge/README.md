# ASTRAL celestial environment bridge
Version 0.2 candidate; SI quantities, source-space geometry and atmospheric controls.
`evaluate(Geometry,Weather)` is stateless and deterministic. Directions are unit ENU, caller supplies UTC ephemeris results. World coordinates +x East, +y Up, +z South. Consumers receive sun and moon direction, apparent geometric angular radius, horizon-visible disk fraction, RGB transmittance, direct normal illuminance estimates and solar radiometric terms (W/m²). Invalid input fails closed; no implicit fallback to fabricated astronomy. Examples not current atmosphere or weather.

### Intended engine ownership
- Astral owns geometry, apparent solar/lunar phase and celestial catalogue time, not exposure.
- Nimbus supplies optical depths and pressure; weather parameters remain fixed in this test. Near-horizon refraction, altitude layers, cloud 3-D scattering and weather data calibration are not included.
- Luminar consumes source-space direction and energy; do not treat direct solar irradiance as display color. Convert the source through TexMat differential transport and viewer exposure separately. Sun/Moon Lux here are exploratory approximate values, not measured local photometry. Astral's sky visibility should use the same optical depth inputs as the scene adapter.
- Hydrology receives only the horizontal solar irradiance (W/m²) for exposed horizontal water and time dt; never add twilight display light as heat. For direct tilted-surface response compute dot(surface normal, sun direction) nonnegative; avoid double-counting horizontal diffuse component.
- `globalHorizontalSolarWm2` is a conservative simplified redistribution of attenuated top-of-atmosphere horizontal energy. No twilight diffuse energy, multiple scattering, spectral band integration, terrain shielding, BRDF, or validated cloud optical properties. Production radiative transfer is HOLD.
- Full Moon normal 0.25 lux at reference distance and Lambert phase response are explicit engineering proxies. Lunar surface anisotropy/opposition, eclipse, libration and actual lunar albedo texture are not qualified.
- Relative optical air mass comes from Kasten–Young with geometric elevation substituted for apparent elevation; below horizon clamped for limb diagnostic. No actual horizon topography assumed.

### Sources
- NASA SVS, Solar Variability and Total Solar Irradiance, reference 1361 W/m²: https://science.nasa.gov/svs/solar-variability-and-total-solar-irradiance-tsi/
- NASA 2021 Annular Solar Eclipse, lunar radius: https://science.nasa.gov/svs/2021-annular-solar-eclipse/
- IAU 2015 B3 nominal solar radius: https://www.iau.org/common/Uploaded%20files/IAUGA2015-Resolution-B3-recommended-nominal-conversion.pdf
- US Naval Observatory rise/set/twilight definitions: https://aa.usno.navy.mil/faq/RST_defs
- USNO lunar phases: https://aa.usno.navy.mil/faq/moon_phases
- Kasten & Young (1989) optical air mass reference and apparent-zenith requirements: https://pvlib-python.readthedocs.io/en/stable/reference/generated/pvlib.atmosphere.get_relative_airmass.html
- All remaining illustrative weather/photometric values are declared fixture parameters, not validated meteorology or UK emission measurements.

### Test
`g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic test.cpp -o /tmp/astral-env-test && /tmp/astral-env-test`
Run again under UBSan. 107,381 assertions, maximum arithmetic ledger residual 1.137e-13 W/m²; same recorded numerical output across O2/UBSan. A sweep of 1801 altitudes x 5 cloud optical depths checks bounded solar energy, monotonic attenuation, no nighttime horizontal solar input, spectral ordering, disk clipping, and a 1001-point lunar phase check. Not proof of physically accurate atmospheric irradiance.

### Actual ephemeris connection
`astral-ephemeris-bridge.hpp` consumes the independent JPL DE441 table via `astral::observe`, with the nominal IAU solar radius (695,700 km) aligned to the ephemeris. The joined full interval hourly fixture runs Hackney, equator, Sydney and a northern high-latitude site; 280,516 site-hour samples, 1,822,826 assertions, exact angular radius agreement, no horizontal solar budget excess, both night and day and complete lunar phase range. Output clear/cloud GHI sums are scenario energy proxies, NOT observed UK solar energy. O2/UBSan textual output identical.

### Equilibrium tide driver (optional)
`astral-tide.hpp` derives the degree-two solar and lunar forcing potential from the same immutable ephemeris: GM r²/d³ P₂(cos θ), additive, SI m²/s². Equivalent head divides by g₀. This is a theory forcing proxy, not a geographically accurate tide, flood, current or water-level model. The hydrology caller must resolve bathymetry, coast, river flow, tide harmonics, lag, resonance, datum and friction. No infrastructure actuation. Tests across all 70,129 hourly samples in Hackney plus antipodal comparison verified 210,393 assertions, spherical mean P₂ within 5e-9, additive residual 4.44e-16 m²/s²; all old simulation paths unchanged. Constants: lunar GM from https://ssd.jpl.nasa.gov/astro_par.html ; IAU nominal solar GM above; physical context https://science.nasa.gov/moon/tides/.

### ERFA apparent star transform and constellation registration
`astral-star-erfa.hpp` uses the actual v2.0.1 ERFA release (3-clause BSD, from https://github.com/liberfa/erfa/releases/tag/v2.0.1); proper motion is applied in ICRS using the epoch then cached eraApco13/Atciqz/Atioq calculates observed airless ENU. No parallax/radial-velocity input in cooked catalogue; no refraction, default polar motion and DUT1 zero unless supplied. Eight observer-site/date combinations flagged ERFA future-year warnings because leap-second changes are unknown; keep as approximate time until updated Earth-orientation data. 248,592 actual positions compared, 501,776 assertions, exact cached vs all-in-one ERFA to 3.21e-10 arcsec (same library algorithms, not independent sky measurements), earlier mean-date model differs RMS 18.62 arcsec / max 26.73 arcsec. Near-horizon differences 3. Library upstream tests passed. Full fixture generated from actual HIP research catalogue, not commercially cleared.
`astral-region-erfa.hpp` uses ERFA IAU2006 Besselian-epoch mean precession to B1875 and the Roman boundary lookup. Classifies all 15,537 source positions into all 88 names; 12 known bright stars agree; 47 positions differed on one or more of sixteen one-arcminute directional edge probes. This does not implement exact historical FK4 realization or prove a rigorous boundary distance; hold uncertain rows for a proper historical transform. IAU Roman table source and rights status in catalogue bundle.

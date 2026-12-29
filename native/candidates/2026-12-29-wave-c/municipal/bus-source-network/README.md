# TEEF London bus network — SOL/Luna Wave 01

Source-bound London-wide bus network, stop candidates and planned timetables, with a deterministic headless simulator. **Not a completed live TEEF installation.** The archive is pinned to TfL iBus Base Version 20261223: service days 22 December 2026 through 21 January 2027 inclusive, Europe/London. Data may extend beyond Greater London where TfL services do.

| Layer | What this release verifies |
|---|---|
| Published geometry | All 764 contract lines (694 distinct public labels), 1,641 separately directed road-centreline runs, 412,514 exact source point tuples. |
| Published stop order | 764/764 pattern archives, 2,963 passenger patterns and 118,883 ordered calls. All 27,448 source stop records are retained, including non-passenger/service points. |
| Pattern-to-road linkage | 1,079 passenger patterns across 471 contract lines have an unambiguous or millimetre-equivalent matching directed run. 1,884 stay on hold: 541 lack a unique contiguous same-direction run candidate and 1,343 have ambiguous path or stop projection. |
| Physical stop candidates | 15,631 exact active marked NaPTAN ATCO points confirmed within 12 m by matching iBus stop identity; 17,894 matching iBus aliases. 381 point anchors in the verified Hackney scene boundary with true native X/Z. No installed stop, guessed elevation, surveyed kerb, shelter or painted cage. |
| Planned timetables | 451,311 exact dated-template records covering 2,594,080 scheduled trip instances across 761 contract lines and 2,933 passenger patterns over the 31-day version. Calendar masks preserve each source day, including overnight starts on the next wall-clock date. |
| Headless vehicle movement | 159,387 timetable templates across 452 contract lines are admitted for schedule-bound movement; 879,528 dated instances. The other 291,924 are retained as timetables, not fitted to guessed roads/speeds. |
| Bus priority | 1,232 TfL lane records, 730 source lanes joined to 2,544 directed route-arc windows. A simulated bus may select a corridor only in the right direction, on time, and with a uniquely available verified map lane. Zero native map lane edges were supplied, so the default replay never steers into a lane without that proof. |

The data are **published plans**, not actual live vehicle times, registered live buses, closures, real-time arrivals, or timetable accuracy on a different date. Movement follows the actual source road polyline between verified stops; it is a linear scheduled interpolation, not a traffic dynamics or legal-speed model (the largest admitted leg averages 34.875 m/s, not speed-qualified for a real bus road). Source lane lines do not identify the surveyed lane boundary or current temporary restrictions. No proprietary street imagery is bundled.

## Run

Extract into an empty directory. Headless runtime and verification need Python 3.10+ and a standard IANA timezone database; no network, NumPy, or engine required for the bundled outputs.

```sh
python test_playback.py
python playback.py --step 5
python route_query.py N55 2026-12-29 --operator IF --journey 108028 --at-service-second 88000
python verify_schedule.py --independent qa/luna
sha256sum -c SHA256SUMS  # use a fresh extraction first; tests regenerate some proof files
```

The last position query is service day 29 December, actual London wall clock 30 December 00:26:40. Clock times at or above 24:00 are not moved onto a different service calendar. `route_query.py` returns only exact matching records and leaves held runs as timetable-only. `service/trip-demo.csv` contains four complete service runs: 55 one direction, N55 overnight one direction, and 106 both directions. Replay compares 13,504 seconds, 404 scheduled arrival/departure points and 2,524 scenario assertions on mock native-edge availability and closure, with real source corridor direction and times. This does not assert live in-game use. See `DATA-SCHEMA.md` for the lane and route contracts. The independent Luna 106 fixture has a generic IF value in its route header; the verified source archive and every trip block identify LG. Verification follows the archive and block, not that header.

## Provenance and rebuild

The SOL coordination lane joined outputs from three independent Luna lanes (route/stop topology, timetable/calendar and lane evidence). See `provenance/sources.json` and the three official archive digest tables; `qa/` contains the independent cross-check and methods. The publisher does not provide an explicit pattern-to-run key. Its iBus spec also says some passenger paths concatenate multiple runs. Resolve those only when directed source subpaths and stop topology are unambiguous; do not treat every centreline as a safe usable path. The next production gates are branch and multi-run reconciliation, native road-edge ownership, stop terrain-height/kerb verification, real temporary restrictions, and timestamped survey evidence for paint and shelter.

Publisher raw bulk archives are not duplicated here. `provenance/ibus-flat1.xml` pins the complete catalogue. To reproduce from the pinned source, copy it to the bundle root as `ibus-flat1.xml`; fetch `Route_Geometry_20261223.zip` and `Stop_Point_20261223.zip` (recorded in `provenance/sources.json`), and use `python fetch.py aux`, `python fetch.py pattern` and `python fetch.py schedule`. If any public file is unavailable, leave the version on hold. XML rebuilding requires lxml; spatial joining requires NumPy. Set `TEEF_NAPTAN_CSV` to the pinned NaPTAN input/export; for lane rebuilding use `gzip -dc data/lane-register.json.gz > lane-input.json` and `TEEF_TFL_LANE_REGISTER` with that path. This gzip is the normalized exact Luna input for lane joining. Local scene projected anchors can be rebuilt with `TEEF_HACKNEY_SCENE_META` pointing to the exact compatible non-bundled Teef scene metadata (whose digest is recorded). Then run `python network.py`, `python schedule.py`, `python bind_service.py`, `python lane_join.py`, and optionally `python stop_stage.py` as inputs permit. The prior DfT snapshot is required for a byte-equivalent stop rebuild; a fresh CSV is a different source version and requires QA again.

### Attribution

**Powered by TfL Open Data**. Contains OS data © Crown copyright and database rights 2016. Geomni UK Map data © and database rights [2019]. TfL iBus and Bus Lanes data are subject to the [TfL Transport Data Service terms](https://tfl.gov.uk/corporate/terms-and-conditions/transport-data-service). TfL GIS layer attribution: Adiona, NMR GIS Team, TfL. NaPTAN data: Department for Transport, [Open Government Licence v3](https://www.nationalarchives.gov.uk/doc/open-government-licence/version/3/). Bank holidays: [GOV.UK](https://www.gov.uk/bank-holidays). No endorsement implied.

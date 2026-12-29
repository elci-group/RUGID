# TEEF London public transport — SOL/Luna Wave 02

A compact append-only, version-pinned extension to **TEEF-London-Bus-Network-SOL-Luna-Wave01**. No title deployment. All data stay in TfL iBus version 20261223, valid for service days 22 December 2026–21 January 2027.

## Improvement verified

- 48 formerly held single-source-run shapes admitted by stricter continuous geometric snap qualification. 1,375 stop calls independently re-derived from integer segment geometry and rational distance tests; all match. Largest new stop offset 14.845m. 1,079 prior shape joins remain bit-for-bit unchanged. Combined 1,127 shapes across 488 contract lines; 1,836 remain held.
- 7,071 additional exact planned timetable templates (42,284 dated trips) are eligible for scheduled headless movement, without changing timetable, calendar day or stop order. Added service on 17 previously unqualified contracts. Combined 166,458 templates / 921,812 dated instances across 469 contract lines, all on original source road paths.
- 81 additional route-associated directional source bus-lane intervals; combined 2,625 intervals on 753 distinct source lane IDs. Zero engine-owned native lane edges authorised. Stop-height/kerb/shelter admission unchanged, no actual game paint or terrain changes.
- Five new complete source timetable replays (104,116,153,225,303): 8,525 exact-repeat seconds and 292 stop arrival/departure assertions.
- All source schedule data remain exact planned service, not observed driving or traffic. Largest newly admitted inter-stop average 29.798m/s; 75 of the new movement templates average above 50mph on at least one leg, in need of explicit road-speed and acceleration/traffic validation before production. 239 newly resolved timed templates remain held by the inherited 35m/s numerical sanity gate. That gate is deliberately not represented as a legal speed limit or realistic dynamics proof.

## What was attempted and held

The official TfL Open GIS [Bus Routes stop-to-stop layer](https://services1.arcgis.com/YswvgzOodUvqkoCN/ArcGIS/rest/services/Buses/FeatureServer/16) was located, its exact count returned 25,000, and its only published statistical week is 13–19 July 2024. The directional route layer /5 returned 1,657 records. See `gis-source-receipt.json`, the exact scoped API responses, and [TfL FOI-1942-2324](https://tfl.gov.uk/corporate/transparency/freedom-of-information/foi-request-detail?referenceId=FOI-1942-2324). Source stop codes are LBSL code strings and not necessarily unique December 2026 iBus stop IDs. The stale layer is held as corroboration only; it did not supply new paths or current service authority.

`stitch.py` tested 98 composite exact-coordinate source paths for 102 held patterns using exact coincident endpoint-to-endpoint or endpoint-to-recorded-interior-vertex joins; no synthetic connectors or reversed segments. No pattern qualified: absent ordered chains, distinct possible paths, unresolved stop ambiguity, and cyclic candidate restrictions. Agent audit separately confirmed B12 true endpoint stitch equals already-published run4 and preserves the ambiguity. No nearest-path heuristic.

`projection.py` removes *only* analytical false local minima at segment endpoints where an adjacent connected, heading-qualified source segment continues strictly downhill in squared distance. It retains all distinct actual minima and tests unique strictly ordered stop arclength across the single unchanged source run. Source stop-to-line <=23m and heading cosine >=.34 retained. It does not choose shortest route, rank separate passages by distance, or reorder calls. Genuine ambiguities, unknown headings, and multiple source runs remain held. Route 55 direction2 pattern 6830, for example, has a source Walthamstow terminal within 1m of the polyline endpoint, but its specified southbound arrival heading directly contradicts northbound source arrival geometry; the published iBus specification defines heading as arrival direction. No terminal exception admitted.

Independent Graham Road diagnostic showed 37 eastbound corridor samples outside the nominal old road mesh width: this is additional evidence for requiring an actual native lane boundary/edge join rather than immediately applying the data to road paint.

## Use as append-only overlay

The full Wave01 archive is a dependency, not duplicated. Extract both packages to separate directories and set `TEEF_WAVE01_ROOT` to the **Wave01 archive root**. Python 3.10+ with standard IANA timezone database is sufficient for verification and playback.

```sh
export TEEF_WAVE01_ROOT=/path/to/wave01
sha256sum -c SHA256SUMS
python verify_delta.py
python replay_delta.py --operator BE --journey 26485 --at-service-second 26200
python replay_delta.py --step 5 > wave02-demo.jsonl
```

The overlay `data/projection-shapes.ndjson.gz` supplies new exact-source joins (keys are disjoint from Wave01). The movement rows in `data/new-movement-service.ndjson.gz` are exact replacement deltas for previously timetable-only journey keys [operator,journeyID]; first eight fields are byte-value identical to normalized Wave01, only movement_admitted changes to true. Do NOT append duplicate active vehicles. `data/new-lane-joins.json.gz` adds distinct candidate source corridor intervals with the same Wave01 schema. The source data files themselves are unchanged, pinned by the receipts. `data/projection-holds.ndjson.gz` is the complete remaining shape HOLD partition including reason. Use `verify_delta.py` to compare to the exact Wave01 version before activating any overlay. Source rebuild scripts need NumPy/lxml (Wave01 environment). Production integration requires native road-edge map reconciliation, current restrictions, physical stops, actual road-speed and vehicle dynamics, and a fully qualified traffic/timetable scheduler.

**Powered by TfL Open Data.** Contains OS data © Crown copyright and database rights 2016. Geomni UK Map data © and database rights [2019]. TfL [Transport Data Service terms](https://tfl.gov.uk/corporate/terms-and-conditions/transport-data-service), [iBus static data specification](https://ibus.data.tfl.gov.uk/ibus-static-data-documentation.pdf). NaPTAN: Department for Transport, Open Government Licence v3. Source GIS: Adiona/NMR GIS Team/TfL. No endorsement implied.

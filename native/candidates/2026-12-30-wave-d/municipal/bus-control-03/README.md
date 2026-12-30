# TEEF London bus network — SOL/Luna Wave03 speed and timetable control

This is an append-only overlay to the exact Wave01/Wave02 source snapshots, **not a new live game build**. All timetable facts, productive stop order and accepted road geometry are untouched. Source dates 22 December 2026–21 January 2027 inclusive. New physical previews remain separately flagged.

## Complete prior movement audit

- Audited all **166,458 previously admitted templates**, 921,812 dated instances and 6,285,936 ordered inter-stop legs.
- **2,180 templates / 13,556 dated instances** now explicitly blocked from ordinary preview dispatch: 965 templates / 6,173 dated instances require more than the universal ordinary bus 70mph ceiling on their inferred source path; another 1,215 / 7,383 dated instances exceed 50mph but need road type, bus length, signed limit and geometry confirmation. The 50mph screen is a conservative project gate, *not a universal London road limit*.
- 164,278 templates / 908,256 dated instances across 461 contract lines remain eligible for **pace-capped headless preview only**; no actual signed-road native dispatch or physical lane-edge permission. 73,229 eligible templates incur at least one later call and 19,608 finish later under the illustrative 20mph, acceleration/deceleration preview. Source schedules remain exact.
- Of the 965 70mph shape contradictions, exactly one retains >70mph even with offset-aware direct stop separation (route 324, nine-second planned leg). 139 exceed 70 only on uncorrected straight stop-point separation, 825 exceed only on inferred route arclength and need branch/loop/projection audit. Four representative raw XML source timings independently matched exactly. These are disagreements in the source inputs or shape associations, not actual bus misconduct.
- Every one of the 75 new Wave02 >50mph templates belongs to route 428, pattern3188, West Hill / Shepherds Lane to West Hill School, 387.380m on the inferred road path; source stop-point direct distance 380.321m. Independent raw XML parsing confirmed all 75 schedules (27 at 13s, 28 at 15s, 20 at 16s), 520 dated instances. Never invent replacement published times.

## Controlled playback

The new deterministic CPU longitudinal trajectory prevents the old linear schedule interpolation from forcing impossible instantaneous speeds. Each source leg begins/ends at rest, has continuous piecewise acceleration, cruise and braking, and uses source road-chainage, not a straight chord. When there is enough time it stretches the rest-to-rest profile to reach a scheduled stop exactly. When late it carries lateness forward and catches up only within the selected pace envelope. The published dwell and timetable facts remain intact. For evidence-limited previews, cap is **20mph**, acceleration 0.8m/s², deceleration 1.0m/s². These are illustrative simulator choices, not legal limits for every road, observed bus calibration, active ISA braking behaviour, curve/lateral force or traffic simulation. All native dispatch is fail-closed while posted road limits/ownership are unresolved. A blocked template can only be previewed explicitly in separate diagnostic mode, never as admitted service.

Actual source-day tests: 66,006 repeat quarter-second checks, 496 exact arrival/departure stops, 484 continuous phase-boundary checks. Sample maximum stop delay (all finish at original time after pace-capped-model recovery): route55 2.937s, N55 127.439s, route106 0s, route104 11.513s, route38 0s; held route428 diagnostic 145.133s. Source priority-corridor time uses actual preview wall time with native map lane still unselected. Route38 passes Graham Road with 295 sampled quarter-seconds on the matched public source corridor.

## Source speed evidence / licensing

- England ordinary bus maxima: [GOV.UK speed limits](https://www.gov.uk/speed-limits), [Highway Code Rule 124](https://www.gov.uk/guidance/the-highway-code/general-rules-techniques-and-advice-for-all-drivers-and-riders-103-to-158). On national single/dual roads 50/60mph; motorway 70mph for buses no longer than 12m and 60mph for longer buses. Posted limits and relevant vehicle constraints may be lower. The legal upper bound does not establish lawful road-level speeds.
- TfL [London digital speed map](https://tfl.maps.arcgis.com/apps/instant/basic/index.html?appid=23ad4edbd905493089048e1bb3ea8da1) is subject to OS public-viewing terms (not unrestricted reuse). Its per-road-link values are estimates and signs/orders take precedence. No protected speed map geometry or values imported. TfL [FOI on ITN data licensing](https://tfl.gov.uk/corporate/transparency/freedom-of-information/foi-request-detail?referenceId=FOI-2181-1718). TfL Bus Safety Standard uses intelligent speed assistance; [vehicle specification](https://foi.tfl.gov.uk/FOI-0400-2324/LBSL_BVS_Attachments_v2.4.pdf#page=103) does not establish the illustrative preview dynamics.
- Graham Road 20mph historical binding: [Gazette notice2324379, made/order effective24 April2015](https://www.thegazette.co.uk/notice/2324379) names Graham Road; [signed2024 Hackney design decision](https://consultation.hackney.gov.uk/streetscene/graham-road-2/results/signed-grahamroad-buslaneextension-dpd.pdf#page=4) corroborates 20mph and proposed lane widths. Exact six route-arc intervals on two prior TfL GIS bus-lane corridor IDs are source-joined as evidence candidates. No latest sign/supersession survey, no native lane speed authorisation; 37 eastbound samples outside nominal scene half-width must remain held.

## Use

Extract Wave01, Wave02 and Wave03 in separate directories. Set `TEEF_WAVE01_ROOT` and `TEEF_WAVE02_ROOT` to extracted package roots. Standard Python3.10+ and IANA timezone data. Existing data files must stay unchanged. Run:

```sh
sha256sum -c SHA256SUMS
python verify_wave03.py
python test_controlled.py
python controlled_playback.py MN 761957 --day 2026-12-29 --at-service-second 32900
python controlled_playback.py MN 796589 --day 2026-12-29 --diagnostic-held
```

`dispatch-holds.ndjson.gz` in `data/` is a keyed deny overlay, not deletion or falsification of a published journey (operator+journeyID, version 20261223). `offset-bound-audit.ndjson.gz` contains one lower-bound diagnostic per held key; subtracting both published offset distances plus rounding margin is a triangle-inequality bound, not survey truth. `speed_audit.py` reconstructs all gate rows from source and `direct_bounds.py` recalculates lower bounds. Native map integration remains HOLD until per-edge posted speed, stop ground/kerb, actual lane ownership, temporary road restrictions and traffic/vehicle simulation are verified.

**Powered by TfL Open Data.** Contains OS data © Crown copyright and database rights 2016. Geomni UK Map data © and database rights [2019]. TfL Transport Data Service terms apply. Gazette/OGL public notice references; no TfL endorsement.

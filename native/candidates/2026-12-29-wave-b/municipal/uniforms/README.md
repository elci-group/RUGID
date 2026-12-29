# TEEF Municipal Operators 0.1 — Astra Low editable art / native gate candidate (HOLD)

Ten fictional municipal/public service operator roles, fifteen wardrobe variants (five with separately selected roadside layers) and a deterministic C++17 authority gate. This is a source-pinned, opt-in integration candidate, **not an installed live TEEF build, not actual staff uniforms, not safety-certified equipment and not a real-world operations guide**. No official insignia, uniform photographs, company logos, personal staff information or functional protective/tactical equipment is copied. This work covers drivers, not passenger/crew staffing or specialist machinery operation.

## Source evidence and bindings
- Hackney Council's historical [recycling announcement](https://news.hackney.gov.uk/news/new-recycling-contractor) described orange high visibility collection uniforms, not a current complete specification.
- [Council Environmental Services announcement](https://news.hackney.gov.uk/news/over-100-hackney-council-cleaning-staff-brought-back-in-house) describes the street cleansing/refuse/recycling services and staff uniforms/PPE; actual present uniform procurement is not established.
- [HSE waste collections](https://www.hse.gov.uk/waste/collection.htm) and [high visibility clothing](https://www.hse.gov.uk/workplacetransport/factsheets/clothing.htm) support broad conspicuity art categories. The inherited ribbons are reflective-looking materials, not calibrated retroreflective PPE or rated protective footwear.
- [TfL historical framework agreement](https://content.tfl.gov.uk/metroline-bus-contract.pdf#page=196) describes employer-issued bus uniforms. A single fictional light-blue shirt is only a placeholder company palette, not a generic actual uniform across all London operators.
- Exact local TEEF Civic Uniforms donor master SHA-256 **eb334bbeba13847cd125ac6966347f55f239b7776bc10194fc650a051f1b21f9**; prior approved H10 / THUMV003 fitted clothing U01 and U04 retained; existing project provenance and donor credits continue to apply. No external photos.
- Five exact model pins: two prior Hackney 26t trade/split RCV art candidates, prior 18t St Helier comparator, fictional VEH-081 maintenance van and V04 fictional civic Sprinter donor; see bindings.hpp. Actual Hackney 18t chassis/body/lift identity remains unconfirmed; the known comparator is not asserted to be that fleet vehicle. The earlier Fuso model dimensional HOLD is not promoted; unsupported bus/grounds/sweeper/cage tipper/patrol identities have no trusted pin here. Driverless DLR and cable are not road-driver assignments.

## Role and state contract

| Role | Cab appearance | Roadside appearance | Abstract simulated service intent (not real procedures) |
|---|---|---|---|
| MU01 refuse | orange/amber | same | collection |
| MU02 recycling | lime/green | same | recycling |
| MU03 food waste | orange/green | same | food collection |
| MU04 street cleansing | lime/teal | same | sweeping |
| MU05 grounds | forest | MU05-R lime/forest | grounds care |
| MU06 highways | orange/navy | same | road care |
| MU07 maintenance van | grey | MU07-R lime/grey | maintenance |
| MU08 parking assistance | navy | MU08-R lime/navy | public assistance |
| MU09 bus operator | blue | MU09-R lime/blue | passenger assistance |
| MU10 civic support | teal | MU10-R orange/teal | civic assistance |

- Driving: exact operator garment code and admitted source, stable vehicle/actor IDs, seated self, no contradictory outside flag. Parked cab: no drive authority until explicit return to driving. 
- Exit: safe parked location, near-zero finite speed, brake, matching assigned role service, clear path, current correct garment and exact verified field wardrobe availability. The actual field variant must be loaded before exit authority is issued. 
- Out: retains same actor identity and model, task only with clear valid site, stationary parked vehicle, outside observation, correct field clothing and role-compatible intent. Return: completion and simulated dwell, clear boarding path, then explicit seated observation; driver cannot propel vehicle while exiting/out/returning. After return, cab garment exact-match is required again. 
- Off-shift: no work authority. Unsupported vehicle, missing admission, arbitrary role or wrong outfit must fail closed. The two-tick completion gate is a fictional debounce, not a real operating time.
- This isolated contract receives world truth from a trusted host; it cannot establish hazards or path clearance itself. Integrating into native TEEF requires binding persistent actors to validated source meshes, routing the actual garment identifier loaded by renderer, the vehicle controller's physical brake/speed/parked state, safe pedestrian path and seat occupancy, and applying Output authority every tick to input/intimation/render. Existing east_traffic.hpp route Trips are ambient repeating services, not full operational schedules, and do not currently provide all of those observations. Do not assume traffic stops are automatically safe exits or load visual body data in lieu of world clearance. No change to original stock runtime made.

## Actual Blender work
The supplied wardrobe.py opens the exact existing Blender master and creates 15 editable collections, 270 independently linked mesh instances and 469,850 triangle instance-sum. It reuses actual approved H10 mesh/UV/weights and 43-joint rest rigs. All 270 mesh geometry signatures matched; all 48 pre-existing material node colour signatures unchanged. All five cab-to-field pairs preserve the same exposed skin geometry hash. New role materials are original palette variations of existing rig-fitted textile, patch and shoulder layers, with original procedural weave nodes and optical role metadata retained. No new geometry is claimed for the underlying original garments. All 15 currently use one donor body; diverse fits and hidden anatomy, full pose/contact, tyre/seat interaction, native cloth cook and full lighting / PS4 remain HOLD. Workbench proof visually verifies palettes on actual geometry; grey skin is Workbench preview, not native skin colour or Luminar proof.

Open the existing original master, run with Blender 4.3.2:
  blender -b ORIGINAL.blend -t 2 --python-exit-code 2 -P wardrobe.py -- --save Municipal-Operators.blend --preview Uniforms.jpg

Without --save the tool audits in memory, keeping original source unchanged; this compact delivery omits a duplicate 24 MB+ compiled master because space is exhausted. The patched scene contains collection instances for all variants; the editable collection assets are in the Blender data. See wardrobe-audit.json for exact counts and IDs. The original source project's rights and credits apply; no new external asset source is claimed.

## Native tests
  g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic test.cpp -o test && ./test
  g++ -std=c++17 -O1 -fsanitize=undefined -fno-sanitize-recover=all test.cpp -o test-ubsan && ./test-ubsan
Both executed and exact matching output: 14 allowed and 106 denied role/class pairs; 172,032 exhaustive phase/observation states; 520,785 assertions. Checks cover complete allowed phase lifecycle, impossible observation combinations, wrong uniform token, unavailable roadway gear, mismatched role/task, moving exit, stopped service, deterministic repeated state decisions, no identity changes and source admission negative controls. The expected 14 role/class permissions are abstract, not 14 admitted actual models. Production native vehicle/wardrobe bindings are still HOLD until true admission.

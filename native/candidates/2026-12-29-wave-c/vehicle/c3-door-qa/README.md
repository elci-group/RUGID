# C0030 source door clearance: dense authored-motion QA
Exact prior C3 Blender master from TEEF-C0030-Citroen-C3-Wave03.zip, Library [private artifact reference omitted]. Master SHA verified by the script. Original source/license remains in that archive; this supplement contains no donor geometry and does not modify the master.
- 1,352 discrete pose evaluations = four doors, 169 points each from 0 to 42° at 0.25°, separately on original donor triangles and evaluated solidify geometry. Each leaf against all other donor components held closed. Existing source rest pair set excluded only by exact triangle identity.
- All 1,344 nonzero samples flag new pairs. First sample 44/37/62/52 (FL/FR/RL/RR), peak 104/94/107/112, 42° 20/27/9/38 matches previous seven-degree audit. Raw vs evaluated shell counts exactly match; geometry rather than cosmetic glazing contributes the new overlap flags.
- Independent actual Blender parent movement cross-check (56 poses) exact overlap identities; max transform discrepancy <0.338 micrometres; source mesh returns to exact rest. Fresh rerun result JSON and console log byte exact.
- A production-qualified gate is not implied: this is discrete BVH surface overlap flags, not continuous sweep or penetration depth. No new movement mode is admitted. No physical OEM hinge, fit, seal, cabin clearance or live game test. Main candidate remains on HOLD; no claim of extra car.
- The SOL Wave03 front lamp patch is a separate source-bound optical supplement to the C3 native adapter (combined asset-quality archive Library [private artifact reference omitted]). It does not solve body motion.
## Reproduce
blender -b /path/to/C0030-Citroen-C3.blend -t 2 --python door_motion_audit.py -- /path/to/output
python plot_doors.py (run beside the JSON)

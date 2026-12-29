# RUGID: combined gameplay physics candidate

This patch includes the previously separately tested static gameplay contact / cooked
scenery work and moving-body contact work. It applies to elci-group/RUGID at
1660da7d0d5ac620ec0935bebbb79aae9e6db97a. Apply the combined patch once; do
not apply either original patch on top.

The combined patch passed a clean-checkout application check and the included
fresh moving contact workload. The two original Deliver reports cover the
separate slices; they are not a combined suite run. These APIs are opt-in and
this is not a mixed moving-body/static scenery qualification.

On a clean, authorized RUGID checkout at the pinned base, check and apply the
patch with Git, then run the qualification specifications
deliver-rugid-physics.toml and deliver-rugid-moving.toml in strict mode.
Use the organization's authenticated Kaptaind setup to create and publish the
commit on a review branch. No commit or push was performed from this computer.

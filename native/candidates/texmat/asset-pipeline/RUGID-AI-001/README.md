# RUGID-AI-001 execution handoff

This bundle contains two local candidate patches. Neither patch was pushed.

| Patch | Apply to Git baseline | Result |
| --- | --- | --- |
| RUGID-Asset-Pipeline.patch | elci-group/RUGID at 1660da7d0d5ac620ec0935bebbb79aae9e6db97a | P0 native static doorway qualified; P2 local activation/rollback slice tested |
| Gavi-TXM-Experimental.patch | elci-group/gavi at 6d1819199485edbd798d34fd4b0d330d2764fb10 | P1 opt-in host texture companion and mip generation tested; not bound to RUGID or a GPU |

Apply each patch with git apply in its own clean pinned checkout. Run the commands in RUGID-Implementation.md and TXM-Contract.md. The patch files add the build and verification tools to the appropriate repos. The separately included previews and logs are evidence, not inputs to either cook. The texture is an owned, generated 33×65 material with seven mips, reused nowhere by the doorway renderer in this build.

RUGID: 131 tests passed (126 library plus five integration); strict Deliver qualification passed. Release remains intentionally non-passing because ten later gates are not qualified. Gavi: 94 opt-in tests and 87 default tests passed. Render is the actual Linux headless runtime projection, not a GPU build or PlayStation capture. No Blender import, CAD import, GVI equivalence, full physics solver integration, or console qualification is claimed.

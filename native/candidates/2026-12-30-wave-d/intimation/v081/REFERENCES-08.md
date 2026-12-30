# Evidence and model boundary
The companion ordinary sensory catalogue sensory-map.json, pinned by SHA in channel-binding.json, supplies the vocabulary. It is a functional ordinary-movement map, not a spatial anatomical nerve map, axonal simulation, physiological recording, or medical tolerance model. Source rig and joint constraints are inherited from preceding releases.

Primary ordinary walking research informing the abstractions:
- Foot placement relies on state estimation during visually guided walking (https://pmc.ncbi.nlm.nih.gov/articles/PMC5288482/): sensory observations and prediction combine in state estimation.
- The critical phase for visual control of human walking over complex terrain (https://pmc.ncbi.nlm.nih.gov/articles/PMC5558990/): support and timing matter for visual planning.
- When is vestibular information important during walking? (https://pubmed.ncbi.nlm.nih.gov/15102904/): head/trunk alignment and placement can have different phase-dependent roles.
- Proprioceptive input overrides vestibulo-spinal drive during human locomotion (https://pubmed.ncbi.nlm.nih.gov/11522959/): somatic and vestibular information interact during movement.
- Cutaneous stimulation of discrete regions of the sole during locomotion produces sensory steering (https://pubmed.ncbi.nlm.nih.gov/25202452/): ordinary foot-surface feedback is phase dependent. No stimulus parameters or anatomical pathways implemented.
- Fast responses to stepping-target displacements when walking (https://doi.org/10.1113/JP278986): prior illustrative minimum visual observation delay (155 ms); not a universal clinical reaction speed.

Fusion weights, confidence ages, 35 ms evidence time constant, deadband, extra 60 ms uncertainty delay budget, head orientation gain and maximum correction are explicit game-engine design choices, not fitted neural functions. No biological nerve conduction, muscle electrical activity, clinical efficacy or neurological tolerance is claimed. Force support uses prior quasi-static Gutenberg stance aggregate rather than nerve data.

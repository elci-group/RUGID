# RUGID ordinary-motion functional sensory map 0.1

This version links ordinary movement controls to evidence-informed game feedback channels from head to toe. It is a functional signal graph, not a mesh of human nerves or an electrophysiological model.

- Vision predicts visible surface geometry before and during a step. Forecast is not a collision observation. Do not give a character prior knowledge of concealed terrain.
- Vestibular and neck/trunk orientation provide the relative orientation context for head/gaze stability and everyday upright movement.
- Limb proprioceptive estimates are joint-local pose and velocity values, not nerve firing rates. Use consistent physiological signs from the joint catalogue.
- Plantar tactile contact and load report observed sole support. Use actual contact events rather than replaying contact based on phase alone. Healthy limb coordination is phase-dependent.
- Central phase and intent are high-level control variables. Local motor targets are bounded by the ordinary joint policy and mechanical contact rules.
- Upper-body and digits have analogous ordinary pose/contact context. Relaxed arm swing should emerge from trunk/limb coordination with mechanical participation rather than arbitrary fixed key poses. Finger posture, hand contact and jaw motion have independent game channels as appropriate; no claim of full physical articulation.

The catalogue refers to broad visual, vestibular, somatic sensory and motor functions; it neither traces individual nerve fibres nor encodes physical geometry. Head, spinal regions, paired shoulders, arms, forearms, hands, digit joints, pelvis, knees, ankles, feet and hallux each have explicit mapping or HOLD. Fixed and currently unsupported components are not assigned invented actuation. Derived joints obtain their control context only through the owning aggregate, preventing duplicate commands.

The 49 direct authored/aggregate controls and 42 mapped THUMV003 appendicular link slots are inherited from the verified Joint Catalogue 0.1. Direct describes a functional API mapping only. It does not imply 49 independently calibrated joint frames or native runtime integration. 106 derived records point to owners; 263 fixed or unsupported records stay HOLD. Geometry still lacks individual cervical, lumbar, jaw, foot digit and other anatomical rig structures noted in the catalogue; no geometric nerve models are provided.

## Runtime adapter contract

Each channel value needs a known flag, confidence, age in seconds, and a value with the indicated semantics. Use the actual camera/locomotion frame, a monotonic simulation clock and explicit unknown state. The adapter tags identify data families, not native APIs:
- ForecastVision carries visible terrain prediction.
- HeadOrientation and TorsoOrientation carry orientation estimates.
- JointPoseVelocity carries current signed state and rate.
- PlantarLoadContact carries actual contact/support state.
- MotorIntent carries bounded intent or proposed target.
- ObservedTerrain, when used for the optional hand channel, denotes current observed surface contact (not arbitrary unseen world data).

The motion solver must still respect its own visible geometry, signed pose limits, valid contacts and time budget. This map provides no neural gains, response thresholds, anatomical locations, injury states, or physical tissue damage mechanisms. Read sources for eight concise study observations. They support the functional roles, not the engineering controller's numeric settings. The hand/jaw generic proxies, central intent and command abstractions are marked authored where evidence does not calibrate them.

## Reproduction

    python build.py /path/joint-catalogue.json sensory-map.json
    python verify.py /path/joint-catalogue.json /path/skeleton-bindings.json

The fixture checks all 418 records, binding completeness, paired-side matching, valid channel types, direct/derived/HOLD boundaries, and required ordinary gait signals on both legs. Schema validation uses jsonschema if installed; the core coverage test is standard Python. These are catalogue tests, not physiological or visual validation.

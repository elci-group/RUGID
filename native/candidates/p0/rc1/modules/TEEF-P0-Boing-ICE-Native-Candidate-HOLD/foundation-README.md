# TEEF generic ICE powertrain study
Two original editable Blender cutaways: a generic 1.5 L-class passenger I4 petrol engine, and a generic 2.0 L-class turbo I4 police-vehicle class. Bore, stroke, rod length, inertia and torque limits are study assumptions, not vehicle-manufacturer specifications. These are initial reusable family definitions, not a model-by-model inventory or production integration.

Open .blend in Blender 4.3; frame 1–73 demonstrates 720 crank degrees, with 10-degree pose samples. The shaft, connecting rods, pistons, cam shafts and valve lifts are independently editable. Front cylinder/cover geometry is intentionally cut away for inspection. Cam timing is a stylised kinematic illustration; no cam-to-valve contact solver, compression thermodynamics, lubrication dynamics, turbo spool/transient or complete vehicle mounting is simulated.

Every mesh and curve has an explicit surface role, including cast iron/aluminium, machined steel, oil-wetted bearing steel, exhaust steel, copper and elastomer. These are TexMat material-definition roles only; integration with the production cooked bank is not yet demonstrated. Blender materials are preview shaders, not equivalent to TexMat physics.

powertrain.py is a deterministic SI prototype (seconds, rad, rad/s, N*m, N, J), not a live game module. It uses a bounded generic combustion torque curve, crank inertia, friction, load and starter, with an optional tyre-force adapter. Events are timed combustion metadata for an external audio adapter only: no audio is synthesized or included. A zero throttle can stall unless another controller supplies idle/starter input. Vehicle-specific data, real audio, full engine thermodynamics, realistic turbo and gearbox calibration, native runtime binding and PS4 performance remain outstanding.
 
Run:
- python powertrain.py
- blender -b --python build.py
- blender -b --python validate.py

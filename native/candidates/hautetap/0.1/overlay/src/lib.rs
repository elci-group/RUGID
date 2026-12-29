pub mod assets;
pub mod beacon;
pub mod cad;
pub mod cell;
pub mod cube3d;
pub mod debug;
pub mod diffuser;
pub mod filters;
pub mod geometry;
pub mod geometry3d;
pub mod imbm;
pub mod input;
pub mod ironbeam;
pub mod layout;
pub mod morphism;
pub mod motion3d;
pub mod ocrs;
pub mod ontology;
pub mod physics;
pub mod platform;
pub mod platforms;
pub mod projector;
pub mod rdf;
pub mod renderer;
pub mod runtime;
pub mod scheduler;
pub mod shapes3d;
pub mod signal;
pub mod spatial;
pub mod svg;
pub mod telemetry;
pub mod temporal;
pub mod typewriter;
pub mod widgets; // Observer-Centric Reality Solver (PoC)

/// Opt-in material and visual-placement companion; never part of the physics loop.
#[cfg(feature = "haute-tap")]
pub mod haute;

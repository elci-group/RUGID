use crate::cell::CellId;
use crate::geometry3d::Point3D;
use crate::physics::core::PhysicsState;
use std::collections::HashMap;

pub struct PhysicsSystem {
    pub(super) timeline: super::timeline::Timeline,
    pub gravity: Point3D,
    pub states: HashMap<CellId, PhysicsState>,
}

impl Default for PhysicsSystem {
    fn default() -> Self {
        Self::new()
    }
}

impl PhysicsSystem {
    pub fn new() -> Self {
        Self {
            gravity: Point3D::new(0.0, 9.81, 0.0), // Default gravity (down is +Y in screen coords usually, but let's assume +Y is down)
            states: HashMap::new(),
            timeline: Default::default(),
        }
    }

    pub fn register(&mut self, id: CellId, state: PhysicsState) {
        self.timeline.forget(id);
        self.states.insert(id, state);
    }

    pub fn tick(&mut self, dt: f32) {
        if let Ok(step) = std::time::Duration::try_from_secs_f32(dt) {
            self.advance(step).expect("physics clock overflow");
        }
    }

    /// Get the calculated translation offset for a body (displacement from origin)
    pub fn get_deltas(&self) -> HashMap<CellId, Point3D> {
        let mut deltas = HashMap::new();
        for (id, state) in &self.states {
            // Publish the final position even when support arrests a moving body.
            if !state.is_static || state.mass > 0.0 {
                deltas.insert(*id, state.position);
            }
        }
        deltas
    }
}

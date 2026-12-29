// Standalone adapter. RUGID provides this type in src/geometry3d.rs.
pub mod geometry3d {
    #[derive(Debug, Clone, Copy, PartialEq)]
    pub struct Point3D {
        pub x: f32,
        pub y: f32,
        pub z: f32,
    }
    impl Point3D {
        pub fn new(x: f32, y: f32, z: f32) -> Self {
            Self { x, y, z }
        }
    }
}
#[path = "physics/biomechanics.rs"]
pub mod biomechanics;

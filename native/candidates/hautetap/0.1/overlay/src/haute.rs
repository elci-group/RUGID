//! RUGID-to-HauteTAP bridge. The renderer borrows mesh and material data;
//! a physics tick is never run or mutated from this module.
use crate::{ironbeam::formats::rgd::RgdMeshChunk, physics::PhysicsState};
pub use haute_tap::{AssetId, Config, Demand, Error, Key, Placement, Stats, Tap};

#[derive(Debug)]
pub struct Draw<'a> {
    pub mesh: &'a RgdMeshChunk,
    pub placement: Placement,
    /// Top-left-origin straight-alpha sRGB; the host owns upload/render policy.
    pub texture: Option<TextureView<'a>>,
    pub fallback_rgba: [u8; 4],
}
#[derive(Debug)]
pub struct TextureView<'a> {
    pub width: u32,
    pub height: u32,
    pub rgba: &'a [u8],
}

/// Validate a read-only local mesh once. Per-frame views then need only
/// one translation, two translated extrema, and a material lookup.
pub struct Binding<'a> {
    mesh: &'a RgdMeshChunk,
    low: [f32; 3],
    high: [f32; 3],
}
impl<'a> Binding<'a> {
    pub fn new(mesh: &'a RgdMeshChunk) -> Result<Self, Error> {
        if mesh.vertices.is_empty()
            || mesh.vertices.len() > 65535
            || mesh.indices.is_empty()
            || mesh.indices.len() > 3 * 65535
            || mesh.indices.len() % 3 != 0
            || mesh
                .indices
                .iter()
                .any(|&i| i as usize >= mesh.vertices.len())
        {
            return Err(Error::BadGeometry);
        }
        let mut low = [f32::INFINITY; 3];
        let mut high = [f32::NEG_INFINITY; 3];
        for v in &mesh.vertices {
            Placement::new(v.position, [0.; 3])?;
            if v.uv.iter().any(|f| !f.is_finite()) {
                return Err(Error::BadGeometry);
            }
            for (axis, p) in v.position.into_iter().enumerate() {
                low[axis] = low[axis].min(p);
                high[axis] = high[axis].max(p);
            }
        }
        Ok(Self { mesh, low, high })
    }

    pub fn view<'b>(
        &'b self,
        tap: &'b Tap,
        body: &PhysicsState,
        visual_offset: [f32; 3],
        material: &Key,
    ) -> Result<Draw<'b>, Error> {
        if self.mesh.material_id != material.asset() {
            return Err(Error::BadGeometry);
        }
        let p = body.position;
        let placement = Placement::new([p.x, p.y, p.z], visual_offset)?;
        placement.position(self.low)?;
        placement.position(self.high)?;
        let texture = tap.texture(material).map(|t| TextureView {
            width: t.width,
            height: t.height,
            rgba: &t.rgba,
        });
        Ok(Draw {
            mesh: self.mesh,
            placement,
            texture,
            fallback_rgba: [110, 115, 122, 255],
        })
    }
}

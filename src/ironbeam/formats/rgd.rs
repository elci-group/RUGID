//! IronBeam RGD Format
//!
//! Native binary format for RUGID assets.

use crate::cad::BoundingBox;
use crate::geometry3d::Point3D;
use std::collections::HashSet;
use std::fs::File;
use std::io::{self, Read, Write};
use std::path::Path;

#[repr(C)]
#[derive(Clone, Copy, Debug, bytemuck::Pod, bytemuck::Zeroable)]
pub struct RgdHeader {
    /// Magic bytes: "RUGID\0\0\0"
    pub magic: [u8; 8],

    /// Format version (major.minor.patch as u8s, 1 reserved)
    pub version: [u8; 4],

    /// Flags
    pub flags: u32,

    /// Number of mesh chunks
    pub mesh_count: u32,

    /// Number of material chunks
    pub material_count: u32,

    /// Number of animation chunks
    pub animation_count: u32,

    /// Padding for alignment
    pub _padding: [u8; 4],

    /// Offset to chunk table
    pub chunk_table_offset: u64,
}

#[derive(Clone, Debug)]
pub struct RgdMeshChunk {
    pub name: String,
    pub vertices: Vec<RgdVertex>,
    pub indices: Vec<u32>,
    pub bounds: BoundingBox,
    pub material_id: u32,
}

#[repr(C)]
#[derive(Clone, Copy, Debug, bytemuck::Pod, bytemuck::Zeroable)]
pub struct RgdVertex {
    pub position: [f32; 3],
    pub normal: [f32; 3],
    pub uv: [f32; 2],
    pub color: [u8; 4],
}

const MAGIC: [u8; 8] = *b"RUGID\0\0\0";
const LEGACY: [u8; 4] = [1, 0, 0, 0];
const STATIC_V2: [u8; 4] = [2, 0, 0, 0];
const HEADER_SIZE: usize = 40;
const TABLE_ENTRY: usize = 16;
const MESH_PREFIX: usize = 40;
const VERTEX_SIZE: usize = 36;
const MAX_MESHES: usize = 4096;
const MAX_NAME_BYTES: usize = 255;
pub const MAX_RGD_BYTES: usize = 64 * 1024 * 1024;

#[derive(Debug)]
pub enum RgdError {
    Io(io::Error),
    InvalidMagic,
    InvalidVersion,
    Invalid(&'static str),
}

impl From<io::Error> for RgdError {
    fn from(err: io::Error) -> Self {
        Self::Io(err)
    }
}

impl std::fmt::Display for RgdError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            Self::Io(err) => write!(f, "RGD I/O: {err}"),
            Self::InvalidMagic => f.write_str("invalid RGD magic"),
            Self::InvalidVersion => f.write_str("unsupported RGD version"),
            Self::Invalid(detail) => write!(f, "invalid RGD: {detail}"),
        }
    }
}

impl std::error::Error for RgdError {}

pub struct RgdDocument {
    pub header: RgdHeader,
    pub meshes: Vec<RgdMeshChunk>,
}

impl Default for RgdDocument {
    fn default() -> Self {
        Self::new()
    }
}

fn header(version: [u8; 4], mesh_count: u32, chunk_table_offset: u64) -> RgdHeader {
    RgdHeader {
        magic: MAGIC,
        version,
        flags: 0,
        mesh_count,
        material_count: 0,
        animation_count: 0,
        _padding: [0; 4],
        chunk_table_offset,
    }
}

struct Bytes<'a>(&'a [u8]);

impl<'a> Bytes<'a> {
    fn take(&mut self, len: usize) -> Result<&'a [u8], RgdError> {
        let part = self
            .0
            .get(..len)
            .ok_or(RgdError::Invalid("truncated field"))?;
        self.0 = &self.0[len..];
        Ok(part)
    }

    fn array<const N: usize>(&mut self) -> Result<[u8; N], RgdError> {
        Ok(self.take(N)?.try_into().expect("exact checked length"))
    }

    fn u32(&mut self) -> Result<u32, RgdError> {
        Ok(u32::from_le_bytes(self.array()?))
    }

    fn offset(&mut self) -> Result<usize, RgdError> {
        usize::try_from(u64::from_le_bytes(self.array()?))
            .map_err(|_| RgdError::Invalid("offset outside host range"))
    }

    fn floats<const N: usize>(&mut self) -> Result<[f32; N], RgdError> {
        let mut values = [0.0; N];
        for value in &mut values {
            *value = f32::from_le_bytes(self.array()?);
        }
        Ok(values)
    }
}

fn mesh_size(name: usize, vertices: usize, indices: usize) -> Result<usize, RgdError> {
    if !(1..=MAX_NAME_BYTES).contains(&name) || vertices < 3 || indices < 3 || indices % 3 != 0 {
        return Err(RgdError::Invalid("invalid mesh name or triangle counts"));
    }
    vertices
        .checked_mul(VERTEX_SIZE)
        .and_then(|bytes| indices.checked_mul(4).and_then(|i| bytes.checked_add(i)))
        .and_then(|bytes| bytes.checked_add(MESH_PREFIX + name))
        .filter(|&size| size <= MAX_RGD_BYTES)
        .ok_or(RgdError::Invalid("mesh exceeds decoded budget"))
}

fn axis(point: Point3D) -> [f32; 3] {
    [point.x, point.y, point.z]
}

fn validate_mesh(mesh: &RgdMeshChunk) -> Result<usize, RgdError> {
    let size = mesh_size(mesh.name.len(), mesh.vertices.len(), mesh.indices.len())?;
    let min = axis(mesh.bounds.min);
    let max = axis(mesh.bounds.max);
    if mesh.name.chars().any(char::is_control) {
        return Err(RgdError::Invalid("mesh name contains a control character"));
    }
    if !(0..3).all(|i| min[i].is_finite() && max[i].is_finite() && min[i] <= max[i]) {
        return Err(RgdError::Invalid("invalid mesh bounds"));
    }
    if mesh.vertices.iter().any(|v| {
        v.position
            .iter()
            .chain(&v.normal)
            .chain(&v.uv)
            .any(|n| !n.is_finite())
            || !(0..3).all(|i| min[i] <= v.position[i] && v.position[i] <= max[i])
    }) {
        return Err(RgdError::Invalid(
            "non-finite vertex or vertex outside bounds",
        ));
    }
    for t in mesh.indices.chunks_exact(3) {
        if t.iter().any(|&i| i as usize >= mesh.vertices.len())
            || t[0] == t[1]
            || t[1] == t[2]
            || t[0] == t[2]
        {
            return Err(RgdError::Invalid("invalid triangle indices"));
        }
    }
    Ok(size)
}

fn put_u32(out: &mut Vec<u8>, value: u32) {
    out.extend(value.to_le_bytes());
}

fn put_floats(out: &mut Vec<u8>, values: &[f32]) {
    for value in values {
        out.extend(value.to_le_bytes());
    }
}

impl RgdDocument {
    pub fn new() -> Self {
        Self {
            header: header(STATIC_V2, 0, HEADER_SIZE as u64),
            meshes: Vec::new(),
        }
    }

    /// Static v2 uses little endian throughout. The 40-byte header precedes
    /// a table of absolute offset/length u64 pairs. Each contiguous mesh is
    /// name length, material binding ID, vertex count, index count (all
    /// u32), min/max float3, UTF-8 name, vertices and u32 triangle indices.
    /// Material IDs are external bindings; inline material and animation
    /// chunks are not supported in this profile.
    pub fn encode(&self) -> Result<Vec<u8>, RgdError> {
        if self.header.magic != MAGIC {
            return Err(RgdError::InvalidMagic);
        }
        if self.header.version != STATIC_V2 {
            return Err(RgdError::InvalidVersion);
        }
        if self.header.flags != 0
            || self.header._padding != [0; 4]
            || self.header.material_count != 0
            || self.header.animation_count != 0
        {
            return Err(RgdError::Invalid("unsupported header features"));
        }
        if !(1..=MAX_MESHES).contains(&self.meshes.len()) {
            return Err(RgdError::Invalid("static mesh count outside budget"));
        }

        let mut total = HEADER_SIZE + self.meshes.len() * TABLE_ENTRY;
        let mut spans = Vec::with_capacity(self.meshes.len());
        let mut names = HashSet::with_capacity(self.meshes.len());
        for mesh in &self.meshes {
            let len = validate_mesh(mesh)?;
            if !names.insert(&mesh.name) {
                return Err(RgdError::Invalid("duplicate mesh name"));
            }
            spans.push((total, len));
            total = total
                .checked_add(len)
                .filter(|&size| size <= MAX_RGD_BYTES)
                .ok_or(RgdError::Invalid("asset exceeds decoded budget"))?;
        }

        let mut out = Vec::with_capacity(total);
        out.extend(MAGIC);
        out.extend(STATIC_V2);
        put_u32(&mut out, 0);
        put_u32(&mut out, self.meshes.len() as u32);
        out.extend([0; 12]);
        out.extend((HEADER_SIZE as u64).to_le_bytes());
        for (offset, size) in spans {
            out.extend((offset as u64).to_le_bytes());
            out.extend((size as u64).to_le_bytes());
        }
        for mesh in &self.meshes {
            put_u32(&mut out, mesh.name.len() as u32);
            put_u32(&mut out, mesh.material_id);
            put_u32(&mut out, mesh.vertices.len() as u32);
            put_u32(&mut out, mesh.indices.len() as u32);
            put_floats(&mut out, &axis(mesh.bounds.min));
            put_floats(&mut out, &axis(mesh.bounds.max));
            out.extend(mesh.name.as_bytes());
            for v in &mesh.vertices {
                put_floats(&mut out, &v.position);
                put_floats(&mut out, &v.normal);
                put_floats(&mut out, &v.uv);
                out.extend(v.color);
            }
            for &index in &mesh.indices {
                put_u32(&mut out, index);
            }
        }
        debug_assert_eq!(out.len(), total);
        Ok(out)
    }

    pub fn decode(data: &[u8]) -> Result<Self, RgdError> {
        if data.len() > MAX_RGD_BYTES {
            return Err(RgdError::Invalid("asset exceeds decoded budget"));
        }
        let mut input = Bytes(data);
        if input.array::<8>()? != MAGIC {
            return Err(RgdError::InvalidMagic);
        }
        let version = input.array::<4>()?;
        if version != LEGACY && version != STATIC_V2 {
            return Err(RgdError::InvalidVersion);
        }
        let flags = input.u32()?;
        let mesh_count = input.u32()? as usize;
        let material_count = input.u32()?;
        let animation_count = input.u32()?;
        let padding = input.array::<4>()?;
        let table_offset = input.offset()?;
        if flags != 0 || material_count != 0 || animation_count != 0 || padding != [0; 4] {
            return Err(RgdError::Invalid("unsupported header features"));
        }

        if version == LEGACY {
            if mesh_count != 0 || table_offset != 0 || !input.0.is_empty() {
                return Err(RgdError::Invalid(
                    "v1 supports only the legacy empty header",
                ));
            }
            return Ok(Self {
                header: header(LEGACY, 0, 0),
                meshes: Vec::new(),
            });
        }

        if table_offset != HEADER_SIZE || !(1..=MAX_MESHES).contains(&mesh_count) {
            return Err(RgdError::Invalid("invalid static mesh table"));
        }
        let mut table = Bytes(input.take(mesh_count * TABLE_ENTRY)?);
        let mut expected = HEADER_SIZE + mesh_count * TABLE_ENTRY;
        let mut chunks = Vec::with_capacity(mesh_count);
        for _ in 0..mesh_count {
            let offset = table.offset()?;
            let len = table.offset()?;
            if offset != expected {
                return Err(RgdError::Invalid(
                    "chunk gap, overlap or out-of-order offset",
                ));
            }
            let part = input.take(len)?;
            let mut chunk = Bytes(part);
            let name_len = chunk.u32()? as usize;
            let material_id = chunk.u32()?;
            let vertices = chunk.u32()? as usize;
            let indices = chunk.u32()? as usize;
            if mesh_size(name_len, vertices, indices)? != len {
                return Err(RgdError::Invalid("incorrect mesh chunk length"));
            }
            let min = chunk.floats::<3>()?;
            let max = chunk.floats::<3>()?;
            let name = std::str::from_utf8(chunk.take(name_len)?)
                .map_err(|_| RgdError::Invalid("mesh name is not UTF-8"))?;
            chunks.push((chunk, material_id, vertices, indices, min, max, name));
            expected += len; // All lengths are bounded by the input.
        }
        if !input.0.is_empty() {
            return Err(RgdError::Invalid(
                "unexpected bytes after mesh table payload",
            ));
        }
        let mut meshes = Vec::with_capacity(mesh_count);
        let mut names = HashSet::with_capacity(mesh_count);
        for (mut chunk, material_id, vertices, indices, min, max, name) in chunks {
            if !names.insert(name) {
                return Err(RgdError::Invalid("duplicate mesh name"));
            }
            let mut vertex_data = Vec::with_capacity(vertices);
            for _ in 0..vertices {
                vertex_data.push(RgdVertex {
                    position: chunk.floats()?,
                    normal: chunk.floats()?,
                    uv: chunk.floats()?,
                    color: chunk.array()?,
                });
            }
            let mut index_data = Vec::with_capacity(indices);
            for _ in 0..indices {
                index_data.push(chunk.u32()?);
            }
            let mesh = RgdMeshChunk {
                name: name.to_owned(),
                material_id,
                vertices: vertex_data,
                indices: index_data,
                bounds: BoundingBox {
                    min: Point3D::new(min[0], min[1], min[2]),
                    max: Point3D::new(max[0], max[1], max[2]),
                },
            };
            validate_mesh(&mesh)?;
            meshes.push(mesh);
        }
        Ok(Self {
            header: header(STATIC_V2, mesh_count as u32, HEADER_SIZE as u64),
            meshes,
        })
    }

    pub fn save(&self, path: &Path) -> Result<(), RgdError> {
        let bytes = self.encode()?;
        let mut file = File::create(path)?;
        file.write_all(&bytes)?;
        Ok(())
    }

    pub fn load(path: &Path) -> Result<Self, RgdError> {
        let file = File::open(path)?;
        let mut data =
            Vec::with_capacity(file.metadata()?.len().min(MAX_RGD_BYTES as u64 + 1) as usize);
        file.take(MAX_RGD_BYTES as u64 + 1).read_to_end(&mut data)?;
        Self::decode(&data)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn asset() -> RgdDocument {
        let mut doc = RgdDocument::new();
        for (name, material) in [("jamb", 51), ("panel", 73)] {
            let vertices = [[-0.5, 0.0, 0.2], [0.7, 0.0, 0.2], [0.0, 2.0, 0.2]]
                .into_iter()
                .map(|position| RgdVertex {
                    position,
                    normal: [0.0, 0.0, 1.0],
                    uv: [0.125, 0.875],
                    color: [7, 71, 172, 255],
                })
                .collect();
            doc.meshes.push(RgdMeshChunk {
                name: name.to_owned(),
                vertices,
                indices: vec![0, 1, 2],
                bounds: BoundingBox {
                    min: Point3D::new(-0.5, 0.0, 0.2),
                    max: Point3D::new(0.7, 2.0, 0.2),
                },
                material_id: material,
            });
        }
        doc
    }

    #[test]
    fn static_roundtrip_preserves_every_field() {
        let doc = asset();
        let bytes = doc.encode().unwrap();
        assert_eq!(&bytes[0..12], b"RUGID\0\0\0\x02\0\0\0");
        assert_eq!(&bytes[16..20], &[2, 0, 0, 0]);
        assert_eq!(&bytes[32..40], &40u64.to_le_bytes());
        assert_eq!(&bytes[40..48], &72u64.to_le_bytes());
        let decoded = RgdDocument::decode(&bytes).unwrap();
        assert_eq!(decoded.header.mesh_count, 2);
        assert_eq!(decoded.encode().unwrap(), bytes);
        for (actual, expected) in decoded.meshes.iter().zip(&doc.meshes) {
            assert_eq!(actual.name, expected.name);
            assert_eq!(actual.material_id, expected.material_id);
            assert_eq!(actual.indices, expected.indices);
            assert_eq!(actual.bounds.min, expected.bounds.min);
            assert_eq!(actual.bounds.max, expected.bounds.max);
            for (a, e) in actual.vertices.iter().zip(&expected.vertices) {
                assert_eq!(a.position, e.position);
                assert_eq!(a.normal, e.normal);
                assert_eq!(a.uv, e.uv);
                assert_eq!(a.color, e.color);
            }
        }
    }

    #[test]
    fn v1_accepts_only_actual_empty_legacy_header() {
        assert_eq!(std::mem::size_of::<RgdHeader>(), HEADER_SIZE);
        let old = header(LEGACY, 0, 0);
        let golden = bytemuck::bytes_of(&old);
        let read = RgdDocument::decode(golden).unwrap();
        assert_eq!(read.header.version, LEGACY);
        assert!(read.meshes.is_empty());
        assert!(RgdDocument::decode(&golden[..32]).is_err());
        let bad = header(LEGACY, 1, 0);
        assert!(RgdDocument::decode(bytemuck::bytes_of(&bad)).is_err());
    }

    #[test]
    fn truncation_table_alias_counts_and_payload_errors_refuse() {
        let bytes = asset().encode().unwrap();
        for len in 0..bytes.len() {
            assert!(RgdDocument::decode(&bytes[..len]).is_err(), "prefix {len}");
        }
        let mut trailing = bytes.clone();
        trailing.push(0);
        assert!(RgdDocument::decode(&trailing).is_err());
        for (offset, change) in [
            (8, 3u32),                 // version
            (12, 1),                   // unsupported flag
            (24, 1),                   // animation
            (56, 72),                  // alias first chunk
            (80, u32::MAX),            // vertex count
            (116, f32::NAN.to_bits()), // first vertex
            (224, 255),                // triangle index
        ] {
            let mut mutation = bytes.clone();
            mutation[offset..offset + 4].copy_from_slice(&change.to_le_bytes());
            assert!(
                RgdDocument::decode(&mutation).is_err(),
                "mutation at {offset}"
            );
        }
    }

    #[test]
    fn invalid_asset_does_not_truncate_an_existing_file() {
        let temp = tempfile::tempdir().unwrap();
        let path = temp.path().join("asset.rgd");
        asset().save(&path).unwrap();
        let good = std::fs::read(&path).unwrap();
        let mut invalid = asset();
        invalid.meshes[0].indices[0] = 99;
        assert!(invalid.save(&path).is_err());
        assert_eq!(std::fs::read(&path).unwrap(), good);
        assert_eq!(RgdDocument::load(&path).unwrap().encode().unwrap(), good);
        assert!(RgdDocument::new().encode().is_err());
    }
}

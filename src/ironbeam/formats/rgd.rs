//! IronBeam RGD Format
//!
//! Native binary format for RUGID assets.
//!
//! Only the header is implemented. Documents with content are refused in both
//! directions, so that nothing can be lost by saving to this format.

use crate::cad::BoundingBox;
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

#[derive(Debug)]
pub enum RgdError {
    Io(io::Error),
    InvalidMagic,
    InvalidVersion,
    /// The document has content this version cannot read or write
    Unsupported(&'static str),
}

impl std::fmt::Display for RgdError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            RgdError::Io(e) => write!(f, "I/O error: {e}"),
            RgdError::InvalidMagic => write!(f, "not an RGD file"),
            RgdError::InvalidVersion => write!(f, "unsupported RGD version"),
            RgdError::Unsupported(what) => write!(f, "RGD {what} are not implemented yet"),
        }
    }
}

impl std::error::Error for RgdError {}

impl From<io::Error> for RgdError {
    fn from(err: io::Error) -> Self {
        RgdError::Io(err)
    }
}

pub struct RgdDocument {
    pub header: RgdHeader,
    pub meshes: Vec<RgdMeshChunk>,
}

impl Default for RgdDocument {
    fn default() -> Self {
        Self::new()
    }
}

impl RgdDocument {
    pub fn new() -> Self {
        Self {
            header: RgdHeader {
                magic: *b"RUGID\0\0\0",
                version: [1, 0, 0, 0],
                flags: 0,
                mesh_count: 0,
                material_count: 0,
                animation_count: 0,
                _padding: [0; 4],
                chunk_table_offset: 0,
            },
            meshes: Vec::new(),
        }
    }

    /// Write the document. Fails, before touching `path`, if it has meshes.
    pub fn save(&self, path: &Path) -> Result<(), RgdError> {
        if !self.meshes.is_empty() {
            return Err(RgdError::Unsupported("meshes"));
        }

        let mut file = File::create(path)?;

        // Write header
        file.write_all(bytemuck::bytes_of(&self.header))?;

        Ok(())
    }

    pub fn load(path: &Path) -> Result<Self, RgdError> {
        let mut file = File::open(path)?;

        // Read and validate header
        let mut header: RgdHeader = bytemuck::Zeroable::zeroed();
        file.read_exact(bytemuck::bytes_of_mut(&mut header))?;

        if &header.magic != b"RUGID\0\0\0" {
            return Err(RgdError::InvalidMagic);
        }
        if header.version[0] != 1 {
            return Err(RgdError::InvalidVersion);
        }
        if header.mesh_count != 0 || header.material_count != 0 || header.animation_count != 0 {
            return Err(RgdError::Unsupported("chunks"));
        }

        Ok(Self {
            header,
            meshes: Vec::new(),
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn load_bytes(bytes: &[u8]) -> Result<RgdDocument, RgdError> {
        let file = tempfile::NamedTempFile::new().unwrap();
        std::fs::write(file.path(), bytes).unwrap();
        RgdDocument::load(file.path())
    }

    #[test]
    fn test_empty_document_round_trips() {
        let file = tempfile::NamedTempFile::new().unwrap();
        RgdDocument::new().save(file.path()).unwrap();
        let loaded = RgdDocument::load(file.path()).unwrap();
        assert_eq!(loaded.header.version, [1, 0, 0, 0]);
    }

    #[test]
    fn test_saving_meshes_fails_without_touching_the_file() {
        let mut document = RgdDocument::new();
        document.meshes.push(RgdMeshChunk {
            name: "part".into(),
            vertices: Vec::new(),
            indices: Vec::new(),
            bounds: BoundingBox::new(),
            material_id: 0,
        });
        let file = tempfile::NamedTempFile::new().unwrap();
        std::fs::write(file.path(), "precious").unwrap();
        assert!(matches!(
            document.save(file.path()),
            Err(RgdError::Unsupported(_))
        ));
        assert_eq!(std::fs::read(file.path()).unwrap(), b"precious");
    }

    #[test]
    fn test_unreadable_files_are_errors() {
        let mut header = RgdDocument::new().header;
        header.mesh_count = 1;
        assert!(matches!(
            load_bytes(bytemuck::bytes_of(&header)),
            Err(RgdError::Unsupported(_))
        ));
        header.version = [2, 0, 0, 0];
        assert!(matches!(
            load_bytes(bytemuck::bytes_of(&header)),
            Err(RgdError::InvalidVersion)
        ));
        assert!(matches!(load_bytes(&[0; 64]), Err(RgdError::InvalidMagic)));
        assert!(matches!(load_bytes(b"RUGID"), Err(RgdError::Io(_))));
    }
}

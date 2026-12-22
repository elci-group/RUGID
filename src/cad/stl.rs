//! STL File Parser
//!
//! Supports both ASCII and Binary STL formats.
//!
//! # ASCII Format
//! ```text
//! solid name
//!   facet normal ni nj nk
//!     outer loop
//!       vertex v1x v1y v1z
//!       vertex v2x v2y v2z
//!       vertex v3x v3y v3z
//!     endloop
//!   endfacet
//! endsolid name
//! ```
//!
//! # Binary Format
//! ```text
//! [80 bytes] Header
//! [4 bytes]  Number of triangles (u32 LE)
//! For each triangle:
//!   [12 bytes] Normal (3x f32 LE)
//!   [12 bytes] Vertex 1 (3x f32 LE)
//!   [12 bytes] Vertex 2 (3x f32 LE)
//!   [12 bytes] Vertex 3 (3x f32 LE)
//!   [2 bytes]  Attribute byte count
//! ```

use crate::cad::CADMesh;
use crate::geometry3d::Point3D;
use std::path::Path;

/// Bytes before the first triangle of a binary STL: an 80-byte header and a count
const BINARY_PREAMBLE: usize = 84;
/// Bytes per triangle of a binary STL: four 3D vectors and an attribute word
const BINARY_TRIANGLE: usize = 50;

/// Error type for STL parsing
#[derive(Debug)]
pub enum STLError {
    IoError(std::io::Error),
    ParseError(String),
    InvalidFormat(String),
}

impl From<std::io::Error> for STLError {
    fn from(err: std::io::Error) -> Self {
        STLError::IoError(err)
    }
}

impl std::fmt::Display for STLError {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        match self {
            STLError::IoError(e) => write!(f, "IO Error: {}", e),
            STLError::ParseError(s) => write!(f, "Parse Error: {}", s),
            STLError::InvalidFormat(s) => write!(f, "Invalid Format: {}", s),
        }
    }
}

impl std::error::Error for STLError {
    fn source(&self) -> Option<&(dyn std::error::Error + 'static)> {
        match self {
            STLError::IoError(e) => Some(e),
            STLError::ParseError(_) | STLError::InvalidFormat(_) => None,
        }
    }
}

/// Bytes a binary STL should have, going by the triangle count it declares.
/// `None` if there is no complete preamble.
fn declared_binary_len(data: &[u8]) -> Option<u64> {
    let count = u32::from_le_bytes(data.get(80..BINARY_PREAMBLE)?.try_into().ok()?);
    Some(BINARY_PREAMBLE as u64 + u64::from(count) * BINARY_TRIANGLE as u64)
}

/// Determine if STL data is ASCII or Binary.
///
/// Starting with "solid" is not enough: many exporters write that in the binary
/// header too. A length that matches the declared triangle count settles it.
fn is_ascii_stl(data: &[u8]) -> bool {
    declared_binary_len(data) != Some(data.len() as u64)
        && data
            .trim_ascii_start()
            .get(..5)
            .is_some_and(|word| word.eq_ignore_ascii_case(b"solid"))
}

/// Parse an STL file (auto-detects ASCII vs Binary)
pub fn parse_stl(path: impl AsRef<Path>) -> Result<CADMesh, STLError> {
    let path = path.as_ref();
    let data = std::fs::read(path)?;

    if is_ascii_stl(&data) {
        ascii_mesh(&data, path)
    } else {
        binary_mesh(&data)
    }
}

/// Parse ASCII STL format
pub fn parse_ascii_stl(path: &Path) -> Result<CADMesh, STLError> {
    ascii_mesh(&std::fs::read(path)?, path)
}

/// Parse Binary STL format
pub fn parse_binary_stl(path: &Path) -> Result<CADMesh, STLError> {
    binary_mesh(&std::fs::read(path)?)
}

fn ascii_mesh(data: &[u8], path: &Path) -> Result<CADMesh, STLError> {
    // Names are sometimes in a legacy encoding; everything else is ASCII.
    let text = String::from_utf8_lossy(data);
    let mut mesh = CADMesh::new(
        path.file_stem()
            .and_then(|s| s.to_str())
            .unwrap_or("unnamed"),
    );
    // The normal and vertices of the facet being read.
    let mut facet: Option<(Point3D, Vec<Point3D>)> = None;

    for (index, line) in text.lines().enumerate() {
        let error = |message: &str| STLError::ParseError(format!("line {}: {message}", index + 1));
        let words: Vec<&str> = line.split_whitespace().collect();
        let Some(keyword) = words.first() else {
            continue;
        };

        match (keyword.to_ascii_lowercase().as_str(), &mut facet) {
            ("solid", None) => {
                if words.len() > 1 {
                    mesh.name = words[1..].join(" ");
                }
            }
            ("facet", None) => {
                let normal = parse_vector(&words, 2)
                    .ok_or_else(|| error("expected `facet normal x y z`"))?;
                facet = Some((normal, Vec::with_capacity(3)));
            }
            ("vertex", Some((_, vertices))) => {
                let vertex = parse_vector(&words, 1)
                    .filter(is_finite)
                    .ok_or_else(|| error("expected `vertex x y z` with finite numbers"))?;
                vertices.push(vertex);
            }
            ("endfacet", Some((normal, vertices))) => {
                let [v0, v1, v2] = vertices[..] else {
                    return Err(error("a facet must have exactly 3 vertices"));
                };
                mesh.add_triangle(v0, v1, v2, usable_normal(*normal, v0, v1, v2));
                facet = None;
            }
            ("outer" | "endloop", Some(_)) | ("endsolid", None) => {}
            _ => return Err(error(&format!("unexpected `{keyword}`"))),
        }
    }

    if facet.is_some() {
        return Err(STLError::InvalidFormat(
            "file ends in the middle of a facet".to_string(),
        ));
    }
    Ok(mesh)
}

fn binary_mesh(data: &[u8]) -> Result<CADMesh, STLError> {
    let expected = declared_binary_len(data)
        .ok_or_else(|| STLError::InvalidFormat("too short to be an STL file".to_string()))?;
    let count = (expected - BINARY_PREAMBLE as u64) / BINARY_TRIANGLE as u64;
    // Compared before anything is allocated: the count is untrusted.
    if (data.len() as u64) < expected {
        return Err(STLError::InvalidFormat(format!(
            "header declares {count} triangles, which needs {expected} bytes; the file has {}",
            data.len()
        )));
    }

    // Try to extract name from header (often contains model name)
    let header = String::from_utf8_lossy(&data[..80]);
    let name = header
        .trim_matches(char::from(0))
        .split_whitespace()
        .next()
        .unwrap_or("binary_stl");
    let mut mesh = CADMesh::new(name);

    let (triangles, _) = data[BINARY_PREAMBLE..].as_chunks::<BINARY_TRIANGLE>();
    for (index, triangle) in triangles.iter().take(count as usize).enumerate() {
        let vector = |n: usize| {
            let component = |axis: usize| {
                let at = n * 12 + axis * 4;
                f32::from_le_bytes([
                    triangle[at],
                    triangle[at + 1],
                    triangle[at + 2],
                    triangle[at + 3],
                ])
            };
            Point3D::new(component(0), component(1), component(2))
        };
        let (normal, v0, v1, v2) = (vector(0), vector(1), vector(2), vector(3));
        if ![v0, v1, v2].iter().all(is_finite) {
            return Err(STLError::ParseError(format!(
                "triangle {index} has a vertex that is not finite"
            )));
        }
        mesh.add_triangle(v0, v1, v2, usable_normal(normal, v0, v1, v2));
    }
    Ok(mesh)
}

fn is_finite(p: &Point3D) -> bool {
    p.x.is_finite() && p.y.is_finite() && p.z.is_finite()
}

/// Three numbers starting at `words[from]`, with nothing after them.
fn parse_vector(words: &[&str], from: usize) -> Option<Point3D> {
    let [x, y, z] = words.get(from..)? else {
        return None;
    };
    Some(Point3D::new(
        x.parse().ok()?,
        y.parse().ok()?,
        z.parse().ok()?,
    ))
}

/// The stored normal, or one derived from the vertices if it is unusable.
/// STL allows a zero normal to mean "work it out"; used as is, such a facet
/// would be culled and never drawn.
fn usable_normal(normal: Point3D, v0: Point3D, v1: Point3D, v2: Point3D) -> Point3D {
    if is_finite(&normal) && normal.length() > 0.0 {
        return normal;
    }
    (v1 - v0).cross(&(v2 - v0)).normalize()
}

/// Generate a sample STL file for testing (ASCII format)
pub fn generate_sample_stl() -> String {
    r#"solid sample_cube
  facet normal 0 0 -1
    outer loop
      vertex 0 0 0
      vertex 1 0 0
      vertex 1 1 0
    endloop
  endfacet
  facet normal 0 0 -1
    outer loop
      vertex 0 0 0
      vertex 1 1 0
      vertex 0 1 0
    endloop
  endfacet
  facet normal 0 0 1
    outer loop
      vertex 0 0 1
      vertex 1 1 1
      vertex 1 0 1
    endloop
  endfacet
  facet normal 0 0 1
    outer loop
      vertex 0 0 1
      vertex 0 1 1
      vertex 1 1 1
    endloop
  endfacet
  facet normal 0 -1 0
    outer loop
      vertex 0 0 0
      vertex 1 0 1
      vertex 1 0 0
    endloop
  endfacet
  facet normal 0 -1 0
    outer loop
      vertex 0 0 0
      vertex 0 0 1
      vertex 1 0 1
    endloop
  endfacet
  facet normal 1 0 0
    outer loop
      vertex 1 0 0
      vertex 1 0 1
      vertex 1 1 1
    endloop
  endfacet
  facet normal 1 0 0
    outer loop
      vertex 1 0 0
      vertex 1 1 1
      vertex 1 1 0
    endloop
  endfacet
  facet normal 0 1 0
    outer loop
      vertex 0 1 0
      vertex 1 1 0
      vertex 1 1 1
    endloop
  endfacet
  facet normal 0 1 0
    outer loop
      vertex 0 1 0
      vertex 1 1 1
      vertex 0 1 1
    endloop
  endfacet
  facet normal -1 0 0
    outer loop
      vertex 0 0 0
      vertex 0 1 0
      vertex 0 1 1
    endloop
  endfacet
  facet normal -1 0 0
    outer loop
      vertex 0 0 0
      vertex 0 1 1
      vertex 0 0 1
    endloop
  endfacet
endsolid sample_cube
"#
    .to_string()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Write;
    use tempfile::NamedTempFile;

    #[test]
    fn test_parse_ascii_stl() {
        let stl_content = generate_sample_stl();
        let mut temp_file = NamedTempFile::new().unwrap();
        temp_file.write_all(stl_content.as_bytes()).unwrap();

        let mesh = parse_stl(temp_file.path()).unwrap();

        assert_eq!(mesh.name, "sample_cube");
        assert_eq!(mesh.triangles.len(), 12); // A cube has 12 triangles
        assert_eq!(mesh.vertices.len(), 36); // 12 triangles * 3 vertices
    }

    /// Write `data` to a file and parse it.
    fn parse(data: impl AsRef<[u8]>) -> Result<CADMesh, STLError> {
        let mut file = NamedTempFile::new().unwrap();
        file.write_all(data.as_ref()).unwrap();
        parse_stl(file.path())
    }

    /// A binary STL of one triangle, declaring `count` of them.
    fn binary(header: &[u8], count: u32, normal: [f32; 3]) -> Vec<u8> {
        let mut data = vec![0; 80];
        data[..header.len()].copy_from_slice(header);
        data.extend(count.to_le_bytes());
        let vertices = [0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0, 0.0];
        for value in normal.into_iter().chain(vertices) {
            data.extend(value.to_le_bytes());
        }
        data.extend([0, 0]);
        data
    }

    fn facet(normal: &str, vertices: &[&str]) -> String {
        let mut text = format!("solid s\nfacet normal {normal}\nouter loop\n");
        for vertex in vertices {
            text += &format!("vertex {vertex}\n");
        }
        text + "endloop\nendfacet\nendsolid s\n"
    }

    #[test]
    fn test_binary_stl_whatever_the_header_says() {
        for header in [&b"part"[..], b"solid part", b"", b"\xff\xfe"] {
            let mesh = parse(binary(header, 1, [0.0, 0.0, 1.0])).unwrap();
            assert_eq!(mesh.triangles.len(), 1);
            assert_eq!(mesh.vertices[1], Point3D::new(1.0, 0.0, 0.0));
        }
    }

    #[test]
    fn test_binary_stl_with_a_false_count_is_rejected() {
        for count in [2, u32::MAX] {
            let result = parse(binary(b"part", count, [0.0, 0.0, 1.0]));
            assert!(matches!(result, Err(STLError::InvalidFormat(_))));
        }
        assert!(parse(b"tiny").is_err());
        assert!(parse(b"").is_err());
    }

    #[test]
    fn test_corrupt_ascii_stl_is_rejected() {
        let good = ["0 0 0", "1 0 0", "0 1 0"];
        assert!(parse(facet("0 0 1", &good)).is_ok());

        let error = parse(facet("0 0 1", &["0 0 0", "1 0 banana", "0 1 0"])).unwrap_err();
        assert!(error.to_string().contains("line 5"), "{error}");

        for bad in [
            facet("0 0 1", &good[..2]),
            facet("0 0 1", &["0 0 0"; 4]),
            facet("0 0 1", &["nan 0 0", "1 0 0", "0 1 0"]),
            facet("0 0", &good),
            facet("0 0 1", &good).replace("endfacet", ""),
            "solid s\nvertex 0 0 0\n".to_string(),
            "solid s\nfacet normal 0 0 1\nvertex 0 0 0\n".to_string(),
        ] {
            assert!(parse(&bad).is_err(), "{bad}");
        }
    }

    #[test]
    fn test_missing_normals_are_derived() {
        let up = Point3D::new(0.0, 0.0, 1.0);
        for normal in ["0 0 0", "nan nan nan"] {
            let mesh = parse(facet(normal, &["0 0 0", "1 0 0", "0 1 0"])).unwrap();
            assert_eq!(mesh.triangles[0].normal, up);
        }
        let mesh = parse(binary(b"", 1, [f32::NAN; 3])).unwrap();
        assert_eq!(mesh.triangles[0].normal, up);
        let shape = mesh.to_rugid_shape();
        assert!(
            !shape
                .to_svg(Default::default(), 0.0, 0.0, 10.0, 400.0)
                .is_empty()
        );
    }

    #[test]
    fn test_normalizing_an_empty_mesh_is_harmless() {
        let mut mesh = parse("solid nothing\nendsolid nothing\n").unwrap();
        mesh.normalize();
        assert!(mesh.triangles.is_empty());

        let mut point = CADMesh::new("point");
        let p = Point3D::new(3.0, 3.0, 3.0);
        point.add_triangle(p, p, p, p);
        point.normalize();
        assert!(point.vertices.iter().all(is_finite));
    }

    #[test]
    fn test_mesh_normalize() {
        let stl_content = generate_sample_stl();
        let mut temp_file = NamedTempFile::new().unwrap();
        temp_file.write_all(stl_content.as_bytes()).unwrap();

        let mut mesh = parse_stl(temp_file.path()).unwrap();
        mesh.normalize();

        // After normalization, max dimension should be ~1.0
        assert!(mesh.bounds.max_dimension() <= 1.01);
    }
}

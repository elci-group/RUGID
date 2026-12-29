//! P0 cooked static-box assemblies. Metres, Y-up, no external resources.
use super::{
    AssetHash,
    vault::{Kind, RgdVault, invalid, parse_id},
};
use crate::{
    cad::BoundingBox,
    cell::CellId,
    geometry3d::Point3D,
    ironbeam::formats::rgd::{RgdDocument, RgdMeshChunk, RgdVertex},
    physics::{collision::Collider, system::PhysicsSystem},
    renderer::Renderer,
    svg::{SvgAttribute, SvgNode},
};
use std::{
    collections::{BTreeSet, HashMap},
    io,
};

pub const MAX_SOURCE: u64 = 32 * 1024;
const MANIFEST: &str = "RUGID-ASSEMBLY-1 linux-headless";
const RECIPE: &str = "RUGID-BOXES-1 mm y-up";

#[derive(Debug)]
pub struct Part {
    pub name: String,
    pub material: u32,
    pub removable: bool,
    pub min: [f32; 3],
    pub max: [f32; 3],
    pub pivot: [f32; 3],
}

fn point([x, y, z]: [f32; 3]) -> Point3D {
    Point3D::new(x, y, z)
}

fn rgba(material: u32) -> [u8; 4] {
    match material {
        1 => [164, 189, 193, 255],
        2 => [204, 130, 67, 255],
        _ => unreachable!("materials checked by recipe"),
    }
}

pub fn parse_boxes(bytes: &[u8]) -> io::Result<Vec<Part>> {
    if bytes.len() as u64 > MAX_SOURCE {
        return Err(invalid("source box assembly exceeds budget"));
    }
    let mut lines = std::str::from_utf8(bytes)
        .map_err(|_| invalid("invalid UTF-8"))?
        .lines();
    if lines.next() != Some(RECIPE) {
        return Err(invalid("unsupported schema, units or coordinate basis"));
    }
    let mut seen = BTreeSet::new();
    let mut parts = Vec::new();
    for line in lines {
        let (words, count) =
            line.split_ascii_whitespace()
                .fold(([""; 12], 0usize), |(mut fields, len), x| {
                    if len < fields.len() {
                        fields[len] = x;
                    }
                    (fields, len + 1)
                });
        if count != 12 || parts.len() >= 32 {
            return Err(invalid("expected at most 32 parts, each with 12 fields"));
        }
        let name = words[0];
        if name.is_empty()
            || name.len() > 32
            || !name
                .bytes()
                .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-')
            || !seen.insert(name)
        {
            return Err(invalid("invalid or duplicate part ID"));
        }
        let material = match words[1] {
            "1" => 1,
            "2" => 2,
            _ => return Err(invalid("unknown material")),
        };
        let removable = match words[2] {
            "fixed" => false,
            "removable" => true,
            _ => return Err(invalid("unknown physical policy")),
        };
        let mut v = [0.; 9];
        for (out, field) in v.iter_mut().zip(&words[3..]) {
            let mm: i32 = field
                .parse()
                .map_err(|_| invalid("expected integer millimetres"))?;
            if !(-1_000_000..=1_000_000).contains(&mm) {
                return Err(invalid("coordinate exceeds metre-space budget"));
            }
            *out = mm as f32 / 1000.;
        }
        let min = [v[0], v[1], v[2]];
        let max = [v[3], v[4], v[5]];
        let pivot = [v[6], v[7], v[8]];
        if (0..3).any(|i| min[i] >= max[i] || pivot[i] < min[i] || pivot[i] > max[i]) {
            return Err(invalid("invalid solid bounds or pivot outside part"));
        }
        parts.push(Part {
            name: name.into(),
            material,
            removable,
            min,
            max,
            pivot,
        });
    }
    if parts.is_empty() {
        return Err(invalid("empty assembly"));
    }
    Ok(parts)
}

fn mesh(p: &Part, grid: u32) -> RgdMeshChunk {
    let mut vertices = Vec::new();
    let mut indices = Vec::new();
    for axis in 0..3 {
        let u = (axis + 1) % 3;
        let v = (axis + 2) % 3;
        for high in [false, true] {
            let mut normal = [0.; 3];
            normal[axis] = if high { 1. } else { -1. };
            for j in 0..grid {
                for i in 0..grid {
                    let base = vertices.len() as u32;
                    for (a, b) in [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)] {
                        let uv = [a as f32 / grid as f32, b as f32 / grid as f32];
                        let mut position = p.min;
                        position[axis] = if high { p.max[axis] } else { p.min[axis] };
                        let along = |d: usize, k: u32| {
                            if k == grid {
                                p.max[d]
                            } else {
                                p.min[d] + (p.max[d] - p.min[d]) * k as f32 / grid as f32
                            }
                        };
                        position[u] = along(u, a);
                        position[v] = along(v, b);
                        vertices.push(RgdVertex {
                            position,
                            normal,
                            uv,
                            color: rgba(p.material),
                        });
                    }
                    let winding = if high {
                        [0, 1, 2, 0, 2, 3]
                    } else {
                        [0, 2, 1, 0, 3, 2]
                    };
                    indices.extend(winding.into_iter().map(|offset| base + offset));
                }
            }
        }
    }
    RgdMeshChunk {
        name: p.name.clone(),
        vertices,
        indices,
        bounds: BoundingBox {
            min: point(p.min),
            max: point(p.max),
        },
        material_id: p.material,
    }
}

fn geometry(parts: &[Part], grid: u32) -> io::Result<Vec<u8>> {
    let mut doc = RgdDocument::new();
    doc.meshes = parts.iter().map(|p| mesh(p, grid)).collect();
    doc.encode()
        .map_err(|e| io::Error::new(io::ErrorKind::InvalidData, format!("RGD encode: {e:?}")))
}

const PART_MAGIC: &[u8; 8] = b"RGBX01\0\0";
const PART_RECORD: usize = 72;

fn pack_parts(parts: &[Part]) -> Vec<u8> {
    let mut out = Vec::with_capacity(12 + parts.len() * PART_RECORD);
    out.extend(PART_MAGIC);
    out.extend((parts.len() as u32).to_le_bytes());
    for p in parts {
        let mut name = [0; 32];
        name[..p.name.len()].copy_from_slice(p.name.as_bytes());
        out.extend(name);
        out.extend([p.material as u8, u8::from(p.removable), 0, 0]);
        for v in p.min.into_iter().chain(p.max).chain(p.pivot) {
            out.extend(v.to_le_bytes());
        }
    }
    out
}

fn read_parts(bytes: &[u8]) -> io::Result<Vec<Part>> {
    if bytes.len() < 12 || &bytes[..8] != PART_MAGIC {
        return Err(invalid("unknown cooked component table"));
    }
    let count = u32::from_le_bytes(bytes[8..12].try_into().unwrap()) as usize;
    if !(1..=32).contains(&count) || bytes.len() != 12 + count * PART_RECORD {
        return Err(invalid("invalid cooked component table size"));
    }
    let mut seen = BTreeSet::new();
    bytes[12..]
        .chunks_exact(PART_RECORD)
        .map(|r| {
            let n = r[..32].iter().position(|&b| b == 0).unwrap_or(32);
            if n == 0
                || r[n..32].iter().any(|&b| b != 0)
                || !r[..n]
                    .iter()
                    .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || *b == b'-')
                || !seen.insert(&r[..n])
                || !(1..=2).contains(&r[32])
                || r[33] > 1
                || r[34..36] != [0, 0]
            {
                return Err(invalid("invalid cooked component data"));
            }
            let floats = |offset| {
                std::array::from_fn(|i| {
                    let a = offset + 4 * i;
                    f32::from_le_bytes(r[a..a + 4].try_into().unwrap())
                })
            };
            let (min, max, pivot) = (floats(36), floats(48), floats(60));
            if (0..3).any(|i| {
                !(-1000.0..=1000.0).contains(&min[i])
                    || !(-1000.0..=1000.0).contains(&max[i])
                    || min[i] >= max[i]
                    || !(min[i]..=max[i]).contains(&pivot[i])
            }) {
                return Err(invalid("invalid cooked component bounds"));
            }
            Ok(Part {
                name: std::str::from_utf8(&r[..n]).unwrap().into(),
                material: r[32].into(),
                removable: r[33] == 1,
                min,
                max,
                pivot,
            })
        })
        .collect()
}

pub fn cook(vault: &RgdVault, source: &[u8]) -> io::Result<AssetHash> {
    let parts = parse_boxes(source)?;
    let (fine, coarse) = (geometry(&parts, 2)?, geometry(&parts, 1)?);
    let ids = [
        vault.store(Kind::Assembly, &pack_parts(&parts))?,
        vault.store(Kind::Rgd, &fine)?,
        vault.store(Kind::Rgd, &coarse)?,
    ];
    let manifest = format!(
        "{MANIFEST}\n{}\n{}\n{}\n{}\n",
        AssetHash::from_bytes(source),
        ids[0],
        ids[1],
        ids[2]
    );
    vault.store(Kind::Manifest, manifest.as_bytes())
}

pub struct Assembly {
    parts: Vec<Part>,
    source: AssetHash,
    lods: [RgdDocument; 2],
}

impl Assembly {
    pub fn load(vault: &RgdVault, id: AssetHash) -> io::Result<Self> {
        let manifest = vault.read(Kind::Manifest, id)?;
        if manifest.len() > 320 {
            return Err(invalid("manifest exceeds P0 budget"));
        }
        let mut lines = std::str::from_utf8(&manifest)
            .map_err(|_| invalid("invalid manifest UTF-8"))?
            .lines();
        if lines.next() != Some(MANIFEST) {
            return Err(invalid("unsupported manifest or target"));
        }
        let mut next_id = || parse_id(lines.next().ok_or_else(|| invalid("incomplete manifest"))?);
        let (source_id, parts_id, fine, coarse) = (next_id()?, next_id()?, next_id()?, next_id()?);
        if lines.next().is_some() || fine == coarse {
            return Err(invalid("invalid manifest dependencies"));
        }
        let parts = read_parts(&vault.read(Kind::Assembly, parts_id)?)?;
        let load = |key| -> io::Result<RgdDocument> {
            let bytes = vault.read(Kind::Rgd, key)?;
            let doc = RgdDocument::decode(&bytes).map_err(|e| {
                io::Error::new(io::ErrorKind::InvalidData, format!("RGD decode: {e:?}"))
            })?;
            if doc.meshes.len() != parts.len()
                || doc.meshes.iter().zip(&parts).any(|(m, p)| {
                    m.name != p.name
                        || m.material_id != p.material
                        || m.bounds.min != point(p.min)
                        || m.bounds.max != point(p.max)
                        || m.vertices.iter().any(|v| v.color != rgba(p.material))
                })
            {
                return Err(invalid("mesh/material/bounds disagree with assembly"));
            }
            Ok(doc)
        };
        let lods = [load(fine)?, load(coarse)?];
        Ok(Self {
            parts,
            source: source_id,
            lods,
        })
    }

    pub fn parts(&self) -> &[Part] {
        &self.parts
    }

    pub fn source_digest(&self) -> AssetHash {
        self.source
    }

    /// Compare-and-swap after a complete native load. Old immutable roots remain
    /// available for rollback; this operation does not garbage-collect anything.
    pub fn activate(
        vault: &RgdVault,
        expected: Option<AssetHash>,
        next: AssetHash,
    ) -> io::Result<()> {
        vault.activate(expected, next, || Self::load(vault, next).map(drop))
    }

    fn doc(&self, lod: usize) -> io::Result<&RgdDocument> {
        self.lods
            .get(lod)
            .ok_or_else(|| invalid("unknown render LOD"))
    }

    pub fn triangles(&self, lod: usize) -> io::Result<usize> {
        Ok(self
            .doc(lod)?
            .meshes
            .iter()
            .map(|m| m.indices.len() / 3)
            .sum())
    }

    pub fn physics(&self, panel_present: bool) -> PhysicsSystem {
        let mut world = PhysicsSystem::new();
        for (id, p) in self
            .parts
            .iter()
            .enumerate()
            .filter(|(_, p)| panel_present || !p.removable)
        {
            world.register_static_collider(
                CellId(id as u64 + 1),
                Collider::Aabb {
                    min: point(p.min),
                    max: point(p.max),
                },
            );
        }
        world
    }

    /// Orthographic headless inspection, not a production GPU material path.
    pub fn render_svg(&self, lod: usize, panel_present: bool) -> io::Result<String> {
        use std::fmt::Write as _;
        let mut faces = Vec::new();
        for (m, p) in self
            .doc(lod)?
            .meshes
            .iter()
            .zip(&self.parts)
            .filter(|(_, p)| panel_present || !p.removable)
        {
            let [r, g, b, _] = rgba(p.material);
            // One path per coplanar face avoids antialias seams along internal
            // triangle edges, including LODs with different subdivisions.
            let normals = [[1., 0., 0.], [0., -1., 0.], [0., 0., -1.]];
            let mut groups: [(String, f32, u32); 3] =
                std::array::from_fn(|_| (String::new(), 0., 0));
            let project =
                |[x, y, z]: [f32; 3]| (400. + (x + 0.45 * z) * 245., 625. - (y - 0.22 * z) * 245.);
            let depth = |[x, y, z]: [f32; 3]| z - 0.45 * x + 0.22 * y;
            for t in m.indices.chunks_exact(3) {
                let [a, bv, c] = [t[0], t[1], t[2]].map(|i| &m.vertices[i as usize]);
                let Some(face) = normals.iter().position(|n| *n == a.normal) else {
                    continue;
                };
                let (d, z, count) = &mut groups[face];
                let [(x0, y0), (x1, y1), (x2, y2)] = [a, bv, c].map(|v| project(v.position));
                write!(d, "M{x0:.3},{y0:.3} L{x1:.3},{y1:.3} L{x2:.3},{y2:.3} Z ").unwrap();
                *z += depth(a.position) + depth(bv.position) + depth(c.position);
                *count += 3;
            }
            for ((d, z, count), light) in groups.into_iter().zip([0.78, 0.62, 1.0]) {
                if count == 0 {
                    continue;
                }
                let channel = |n: u8| (n as f32 * light) as u8;
                let color = format!("#{:02x}{:02x}{:02x}", channel(r), channel(g), channel(b));
                faces.push((
                    z / count as f32,
                    SvgNode::Path {
                        attributes: vec![SvgAttribute::Fill(color)],
                        d,
                    },
                ));
            }
        }
        faces.sort_by(|a, b| b.0.total_cmp(&a.0));
        let mut renderer = Renderer::new();
        renderer.register_cell(
            CellId(1),
            None,
            SvgNode::Group {
                attributes: vec![],
                transform: None,
                children: faces.into_iter().map(|(_, path)| path).collect(),
            },
        );
        let layer = renderer.render_tick(HashMap::new(), None);
        if !layer.contains("<path") {
            return Err(invalid("renderer returned an empty asset"));
        }
        Ok(format!(
            r##"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 800 700"><rect width="800" height="700" fill="#101d2a"/>{layer}</svg>"##
        ))
    }
}

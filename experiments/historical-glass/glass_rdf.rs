//! Strict authoring and binary resolution for bounded GLASS-001 test plaques.
//! The general RDF converter does not know glass nodes; this is a dedicated
//! registration boundary with the same ::: / :: / [] lexical conventions.
//! No includes, external entities, URI resolution, or source file writes.
use std::collections::{BTreeMap, BTreeSet};

const INPUT_MAX: usize = 8192;
const PACK_MAX: usize = 4096;
pub const SCHEMA: u16 = 1;
pub const CATALOGUE_REVISION: u16 = 1;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Annealed,
    Tempered,
    Laminate,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Role {
    Ply,
    Bond,
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Material {
    pub name: &'static str,
    pub role: Role,
    pub density: f64,
    pub modulus_gpa: f64,
    pub poisson: f64,
    pub refractive_589: f64,
    pub abbe: f64,
    pub absorption_m: f64,
}
// Values are provisional engineering fixtures, not fitted/validated MD results.
pub const SODA_LIME: Material = Material {
    name: "glass.soda_lime.annealed.v1",
    role: Role::Ply,
    density: 2500.,
    modulus_gpa: 70.,
    poisson: 0.23,
    refractive_589: 1.517,
    abbe: 59.,
    absorption_m: 0.45,
};
pub const TEMPERED: Material = Material {
    name: "glass.soda_lime.tempered.fixture.v1",
    ..SODA_LIME
};
pub const PVB: Material = Material {
    name: "polymer.pvb.fixture.v1",
    role: Role::Bond,
    density: 1070.,
    modulus_gpa: 0.02,
    poisson: 0.48,
    refractive_589: 1.485,
    abbe: 35.,
    absorption_m: 4.2,
};
fn resolve(name: &str) -> Option<Material> {
    [SODA_LIME, TEMPERED, PVB]
        .into_iter()
        .find(|x| x.name == name)
}

#[derive(Clone, Debug, PartialEq)]
pub struct Layer {
    pub id: String,
    pub material: Material,
    pub thickness: f64,
    pub source_line: u16,
}
#[derive(Clone, Debug, PartialEq)]
pub struct Assembly {
    pub name: String,
    pub width: f64,
    pub height: f64,
    pub wet: f64,
    pub seed: u32,
    pub kind: Kind,
    pub layers: Vec<Layer>,
    pub columns: u16,
    pub rows: u16,
}
impl Assembly {
    pub fn surface_density(&self) -> f64 {
        self.layers
            .iter()
            .map(|x| x.material.density * x.thickness)
            .sum()
    }
    pub fn pitch(&self) -> f64 {
        self.width / f64::from(self.columns)
    }
}
type Err = String;
fn msg(n: usize, key: &str, reason: &str) -> Err {
    format!("line {n}: {key}: {reason}")
}
fn id(x: &str) -> bool {
    !x.is_empty()
        && x.len() <= 63
        && x.bytes()
            .all(|c| c.is_ascii_alphanumeric() || b"._-".contains(&c))
}
fn number(x: &str) -> Option<f64> {
    let y = x.parse::<f64>().ok()?;
    y.is_finite().then_some(y)
}
fn fields(s: &str, n: usize) -> Result<(&str, BTreeMap<&str, &str>), Err> {
    let (element, rest) = s
        .split_once(":::")
        .ok_or_else(|| msg(n, "RDF", "expected element:::field[value]"))?;
    if !id(element) {
        return Err(msg(n, "RDF", "invalid node identifier"));
    }
    let mut m = BTreeMap::new();
    for field in rest.split("::") {
        let (k, v) = field
            .split_once('[')
            .ok_or_else(|| msg(n, "RDF", "expected field[value]"))?;
        let v = v.strip_suffix(']').ok_or_else(|| msg(n, k, "missing ]"))?;
        if !id(k)
            || v.is_empty()
            || v.len() > 63
            || !v
                .bytes()
                .all(|x| x.is_ascii_alphanumeric() || b"._-+".contains(&x))
        {
            return Err(msg(n, k, "forbidden character, empty value or over-length"));
        }
        if m.insert(k, v).is_some() {
            return Err(msg(n, k, "duplicate field"));
        }
    }
    Ok((element, m))
}
fn take<'a>(m: &mut BTreeMap<&str, &'a str>, key: &str, n: usize) -> Result<&'a str, Err> {
    m.remove(key)
        .ok_or_else(|| msg(n, key, "required field missing"))
}
fn f(m: &mut BTreeMap<&str, &str>, k: &str, n: usize, lo: f64, hi: f64) -> Result<f64, Err> {
    number(take(m, k, n)?)
        .filter(|x| (lo..=hi).contains(x))
        .ok_or_else(|| msg(n, k, "not a finite in-domain number"))
}
fn token(m: &mut BTreeMap<&str, &str>, k: &str, n: usize, want: &str) -> Result<(), Err> {
    if take(m, k, n)? == want {
        Ok(())
    } else {
        Err(msg(n, k, "unsupported value"))
    }
}
fn exact(m: BTreeMap<&str, &str>, n: usize) -> Result<(), Err> {
    m.keys()
        .next()
        .map_or(Ok(()), |k| Err(msg(n, k, "unsupported field")))
}
pub fn parse(text: &str) -> Result<Assembly, Err> {
    if text.len() > INPUT_MAX || !text.is_ascii() {
        return Err(msg(1, "RDF", "expected at most 8 KiB of ASCII"));
    }
    let mut a = None::<Assembly>;
    let mut ids = BTreeSet::new();
    let mut ends = 0u8;
    for (i, raw) in text.lines().enumerate() {
        let n = i + 1;
        if n > 64 || raw.len() > 512 {
            return Err(msg(n, "RDF", "line bound exceeded"));
        }
        let line = raw.trim_end();
        if line.is_empty() || line.trim_start().starts_with('#') {
            continue;
        }
        let indent = if let Some(l) = line.strip_prefix('\t') {
            l
        } else if let Some(l) = line.strip_prefix("    ") {
            l
        } else {
            line
        };
        let (el, mut m) = fields(indent, n)?;
        if a.is_none() {
            if indent != line || el != "glass_assembly" {
                return Err(msg(n, "RDF", "expected one glass_assembly root"));
            }
            token(&mut m, "schema", n, "1")?;
            token(&mut m, "units", n, "SI")?;
            token(&mut m, "frame", n, "fixed_edge_fixture")?;
            token(&mut m, "normal", n, "outward_pos_z")?;
            let name = take(&mut m, "id", n)?.to_owned();
            if !id(&name) {
                return Err(msg(n, "id", "invalid identifier"));
            }
            let (width, height) = (
                f(&mut m, "width_m", n, 0.10, 4.)?,
                f(&mut m, "height_m", n, 0.10, 4.)?,
            );
            let wet = f(&mut m, "wetness", n, 0., 1.)?;
            let seed = take(&mut m, "seed", n)?
                .parse()
                .map_err(|_| msg(n, "seed", "expected u32"))?;
            let columns = take(&mut m, "cols", n)?
                .parse::<u16>()
                .ok()
                .filter(|n| (3..=32).contains(n))
                .ok_or(msg(n, "cols", "must be 3..32"))?;
            let rows = take(&mut m, "rows", n)?
                .parse::<u16>()
                .ok()
                .filter(|n| (3..=32).contains(n))
                .ok_or(msg(n, "rows", "must be 3..32"))?;
            if (width / f64::from(columns) - height / f64::from(rows)).abs() > 1e-9 {
                return Err(msg(
                    n,
                    "grid",
                    "unequal cell pitch is unsupported in this prototype",
                ));
            }
            a = Some(Assembly {
                name,
                width,
                height,
                wet,
                seed,
                kind: Kind::Annealed,
                layers: Vec::new(),
                columns,
                rows,
            });
            exact(m, n)?;
            continue;
        }
        if indent == line {
            return Err(msg(n, "RDF", "expected exactly one indentation level"));
        }
        let a = a.as_mut().unwrap();
        match el {
            "outside" if ends == 0 && a.layers.is_empty() => {
                token(&mut m, "medium", n, "air.v1")?;
                ends = 1;
            }
            "inside" if ends == 1 && !a.layers.is_empty() => {
                token(&mut m, "medium", n, "air.v1")?;
                ends = 2;
            }
            "ply" | "bond" if ends == 1 && a.layers.len() < 3 => {
                let key = take(&mut m, "id", n)?;
                if !id(key) || !ids.insert(key) {
                    return Err(msg(n, "id", "invalid or duplicate layer ID"));
                }
                let material = resolve(take(&mut m, "material", n)?).ok_or(msg(
                    n,
                    "material",
                    "product absent from fixture catalogue",
                ))?;
                let role = if el == "ply" { Role::Ply } else { Role::Bond };
                if material.role != role {
                    return Err(msg(
                        n,
                        "material",
                        "product not appropriate for this layer type",
                    ));
                }
                let thickness = if role == Role::Ply {
                    f(&mut m, "thickness_m", n, 0.002, 0.025)?
                } else {
                    f(&mut m, "thickness_m", n, 0.00035, 0.003)?
                };
                a.layers.push(Layer {
                    id: key.to_owned(),
                    material,
                    thickness,
                    source_line: n as u16,
                });
            }
            _ => return Err(msg(n, el, "unsupported element, position or layer count")),
        }
        exact(m, n)?;
    }
    let mut a = a.ok_or(msg(1, "RDF", "missing glass assembly"))?;
    if ends != 2 {
        return Err(msg(1, "RDF", "both boundary media required"));
    }
    a.kind = match a.layers.as_slice() {
        [l] if l.material == SODA_LIME => Kind::Annealed,
        [l] if l.material == TEMPERED => Kind::Tempered,
        [a, b, c] if a.material == SODA_LIME && b.material == PVB && c.material == SODA_LIME => {
            Kind::Laminate
        }
        _ => {
            return Err(msg(
                1,
                "layers",
                "only single annealed/tempered and symmetric annealed/PVB/annealed are implemented",
            ));
        }
    };
    Ok(a)
}
fn emit_s(v: &mut Vec<u8>, s: &str) {
    v.push(s.len() as u8);
    v.extend_from_slice(s.as_bytes());
}
fn emit_f(v: &mut Vec<u8>, x: f64) {
    v.extend_from_slice(&x.to_le_bytes());
}
pub fn encode(a: &Assembly) -> Vec<u8> {
    let mut out = b"GLASS1\0\0".to_vec();
    out.extend_from_slice(&SCHEMA.to_le_bytes());
    out.extend_from_slice(&CATALOGUE_REVISION.to_le_bytes());
    out.extend_from_slice(&[0; 4]);
    out.extend_from_slice(&a.columns.to_le_bytes());
    out.extend_from_slice(&a.rows.to_le_bytes());
    out.extend_from_slice(&a.seed.to_le_bytes());
    out.push(match a.kind {
        Kind::Annealed => 1,
        Kind::Tempered => 2,
        Kind::Laminate => 3,
    });
    out.push(a.layers.len() as u8);
    emit_s(&mut out, &a.name);
    for t in [a.width, a.height, a.wet] {
        emit_f(&mut out, t);
    }
    for t in &a.layers {
        emit_s(&mut out, &t.id);
        emit_s(&mut out, t.material.name);
        out.extend_from_slice(&t.source_line.to_le_bytes());
        for x in [
            t.thickness,
            t.material.density,
            t.material.modulus_gpa,
            t.material.poisson,
            t.material.refractive_589,
            t.material.abbe,
            t.material.absorption_m,
        ] {
            emit_f(&mut out, x);
        }
    }
    let n = out.len() as u32;
    out[12..16].copy_from_slice(&n.to_le_bytes());
    out
}
pub fn admit(bytes: &[u8], a: &Assembly) -> Result<(), Err> {
    // The validated authoring input and its versioned compiled catalogue remain
    // authoritative: reject arbitrary binary fields rather than silently accepting.
    if bytes.len() > PACK_MAX || bytes != encode(a) {
        Err(
            "GLASS1 incompatible, damaged, or not generated from this RDF/catalogue revision"
                .to_owned(),
        )
    } else {
        Ok(())
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    const SINGLE: &str = include_str!("../fixtures/annealed.rdf");
    const LAMINATE: &str = include_str!("../fixtures/laminate.rdf");
    #[test]
    fn fixed_units_and_ply() {
        let a = parse(SINGLE).unwrap();
        assert_eq!(a.kind, Kind::Annealed);
        assert_eq!(a.columns, 12);
        assert!((a.pitch() - 0.055).abs() < 1e-12);
        assert_eq!(a.surface_density(), 15.);
        assert_eq!(a.layers[0].source_line, 4);
    }
    #[test]
    fn laminate_bond_is_a_real_ordered_layer() {
        let a = parse(LAMINATE).unwrap();
        assert_eq!(a.kind, Kind::Laminate);
        assert!(a.surface_density() > 30.);
        assert_eq!(a.layers[1].material, PVB);
        assert!(parse(&LAMINATE.replace("bond:::", "ply:::")).is_err());
        assert!(parse(&LAMINATE.replace("id[inner]", "id[outer]")).is_err());
    }
    #[test]
    fn malformed_is_fail_closed() {
        for x in [
            SINGLE.replace("0.66", "NaN"),
            SINGLE.replace("0.66", "1e600"),
            SINGLE.replace("units[SI]", "units[mm]"),
            SINGLE.replace("air.v1", "file:///secret"),
            SINGLE.replace("schema[1]", "schema[1]::schema[2]"),
            SINGLE.replace("\tply", "\t\tply"),
            SINGLE.replace("height_m[0.66]", "height_m[0.60]"),
            SINGLE.replace("ply:::", "gap:::"),
            SINGLE.replace("schema[1]", "schema[2]"),
        ] {
            assert!(parse(&x).is_err(), "{x}");
        }
    }
    #[test]
    fn exact_pack_and_truncation_rejection() {
        let a = parse(SINGLE).unwrap();
        let v = encode(&a);
        assert_eq!(admit(&v, &a), Ok(()));
        assert_eq!(v, encode(&a));
        for i in 0..v.len() {
            assert!(admit(&v[..i], &a).is_err());
        }
        for i in 0..v.len() {
            let mut bad = v.clone();
            bad[i] ^= 1;
            assert!(admit(&bad, &a).is_err());
        }
        assert!(admit(&v, &parse(LAMINATE).unwrap()).is_err());
    }
}

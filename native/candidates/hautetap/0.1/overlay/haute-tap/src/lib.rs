//! HauteTAP, a bounded visual companion. It neither owns nor advances physics.
use goya_graphics_ir::reference::{Image, RenderLimits, render};
use goya_gva::{Gva, GvaLimits};
use goya_gvi::{GviLimits, Inventory, ParentBinding};
use std::collections::BTreeMap;

pub const MAX_LIBRARY_ITEMS: usize = 256;
pub const MAX_DEMANDS: usize = 512;
pub const MAX_SOURCE_BYTES: usize = 2 << 20;
pub const MAX_TEXELS_SIDE: u32 = 256;
const MAX_RASTER_BYTES: usize = 32 << 20;
const MAX_ENCODED_BYTES: usize = 32 << 20;
pub type AssetId = u32;

#[derive(Debug, PartialEq, Eq)]
pub enum Error {
    AssetExists,
    UnknownAsset,
    Budget,
    BadRequest,
    BadGeometry,
    Graphics(String),
}

fn graphics(e: impl std::fmt::Display) -> Error {
    Error::Graphics(e.to_string())
}

fn gva_limits() -> GvaLimits {
    let mut l = GvaLimits::default();
    l.container.max_file_len = MAX_SOURCE_BYTES as u64;
    l.container.max_section_len = MAX_SOURCE_BYTES as u64;
    l.max_instances = 2048;
    l.max_geometries = 256;
    l.max_styles = 1024;
    l.max_segments_per_path = 256;
    l.max_total_segments = 32768;
    l
}

fn gvi_limits() -> GviLimits {
    GviLimits {
        gva: gva_limits(),
        max_dimensions: 8,
        max_states: 4096,
        max_projections: 4096,
        max_rows: 32768,
        max_check_steps: 1 << 18,
        max_diff_depth: 8,
        max_diff_ancestors: 128,
    }
}

#[derive(Clone, Debug, Ord, PartialOrd, Eq, PartialEq)]
pub struct Key {
    asset: AssetId,
    /// Certified inventory tuple; empty for a GVA.
    state: Vec<u16>,
}

impl Key {
    pub fn asset(&self) -> AssetId {
        self.asset
    }
}

#[derive(Clone, Debug)]
pub struct Demand {
    pub key: Key,
    pub visible: bool,
    /// Frames to expected first use; zero is immediate.
    pub eta_frames: u16,
    pub screen_pixels: u32,
}

impl Demand {
    /// Predict arrival at a preload radius using two consecutive relative
    /// distances. This is a hint, not frustum or occlusion authority.
    pub fn approaching(
        key: Key,
        previous: f32,
        current: f32,
        preload_radius: f32,
        horizon: u16,
        screen_pixels: u32,
    ) -> Option<Self> {
        if ![previous, current, preload_radius]
            .iter()
            .all(|v| v.is_finite() && *v >= 0.)
        {
            return None;
        }
        let closing = previous - current;
        if current > preload_radius && closing <= 0. {
            return None;
        }
        let eta = if current <= preload_radius {
            0.
        } else {
            ((current - preload_radius) / closing).ceil()
        };
        if eta > f32::from(horizon) {
            return None;
        }
        Some(Self {
            key,
            visible: false,
            eta_frames: eta as u16,
            screen_pixels,
        })
    }
}

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Config {
    pub encoded_bytes: usize,
    pub resident_bytes: usize,
    pub texture_side: u32,
    /// Caller pumps outside the physics tick; each conversion is bounded.
    pub conversions_per_pump: usize,
}

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Stats {
    pub encoded_bytes: usize,
    pub resident_bytes: usize,
    pub rasterized: usize,
    pub evicted: usize,
    pub deferred: usize,
}

enum Source {
    Gva(Box<[u8]>),
    Gvi(Box<[u8]>, ParentBinding, usize),
}

pub struct Tap {
    config: Config,
    sources: BTreeMap<AssetId, Source>,
    textures: BTreeMap<Key, Image>,
    stats: Stats,
}

impl Tap {
    pub fn new(config: Config) -> Result<Self, Error> {
        if !(1..=MAX_ENCODED_BYTES).contains(&config.encoded_bytes)
            || !(4..=MAX_RASTER_BYTES).contains(&config.resident_bytes)
            || !(16..=MAX_TEXELS_SIDE).contains(&config.texture_side)
            || !(1..=8).contains(&config.conversions_per_pump)
            || config.resident_bytes
                < 4 * config.texture_side as usize * config.texture_side as usize
        {
            return Err(Error::Budget);
        }
        Ok(Self {
            config,
            sources: BTreeMap::new(),
            textures: BTreeMap::new(),
            stats: Stats::default(),
        })
    }

    fn admit(&self, id: AssetId, n: usize) -> Result<(), Error> {
        if self.sources.contains_key(&id) {
            return Err(Error::AssetExists);
        }
        if n == 0
            || n > MAX_SOURCE_BYTES
            || self.sources.len() == MAX_LIBRARY_ITEMS
            || n > self.config.encoded_bytes - self.stats.encoded_bytes
        {
            return Err(Error::Budget);
        }
        Ok(())
    }

    pub fn add_gva(&mut self, id: AssetId, bytes: &[u8]) -> Result<(), Error> {
        self.admit(id, bytes.len())?;
        let g = Gva::open(bytes, &gva_limits()).map_err(graphics)?;
        g.verify().map_err(graphics)?;
        self.sources.insert(id, Source::Gva(bytes.into()));
        self.stats.encoded_bytes += bytes.len();
        Ok(())
    }

    pub fn add_gvi(
        &mut self,
        id: AssetId,
        bytes: &[u8],
        parent: ParentBinding,
    ) -> Result<(), Error> {
        self.admit(id, bytes.len())?;
        let slots = Inventory::open(bytes, &parent, &gvi_limits())
            .map_err(graphics)?
            .dimensions()
            .len();
        self.sources
            .insert(id, Source::Gvi(bytes.into(), parent, slots));
        self.stats.encoded_bytes += bytes.len();
        Ok(())
    }

    pub fn state(&self, id: AssetId, assignments: &[(&str, &str)]) -> Result<Key, Error> {
        if assignments.len() > 8 {
            return Err(Error::BadRequest);
        }
        let state = match self.sources.get(&id).ok_or(Error::UnknownAsset)? {
            Source::Gva(_) if assignments.is_empty() => Vec::new(),
            Source::Gva(_) => return Err(Error::BadRequest),
            Source::Gvi(bytes, parent, _) => Inventory::open(bytes, parent, &gvi_limits())
                .map_err(graphics)?
                .state(assignments)
                .map_err(graphics)?,
        };
        Ok(Key { asset: id, state })
    }

    pub fn texture(&self, key: &Key) -> Option<&Image> {
        self.textures.get(key)
    }
    pub fn stats(&self) -> Stats {
        self.stats
    }

    fn raster(&self, key: &Key) -> Result<Image, Error> {
        let draw = match self.sources.get(&key.asset).ok_or(Error::UnknownAsset)? {
            Source::Gva(bytes) => Gva::open(bytes, &gva_limits())
                .map_err(graphics)?
                .to_drawing()
                .map_err(graphics)?,
            Source::Gvi(bytes, parent, _) => {
                let inv = Inventory::open(bytes, parent, &gvi_limits()).map_err(graphics)?;
                let projection = inv.resolve(&key.state).map_err(graphics)?;
                let mut expanded = 0usize;
                let paths = inv.decode_geometry().map_err(graphics)?;
                for i in 0..projection.len() {
                    expanded = expanded
                        .saturating_add(paths[projection.geometry(i) as usize].segments().len());
                    if expanded > 32768 {
                        return Err(Error::Budget);
                    }
                }
                projection.drawing(&paths)
            }
        };
        let extent = draw.width.max(draw.height);
        if draw.width == 0 || draw.height == 0 {
            return Err(Error::BadGeometry);
        }
        let scale =
            f64::from(self.config.texture_side) * 1000.0 / f64::from(extent) * (1.0 - 1e-10);
        render(
            &draw,
            scale,
            &RenderLimits {
                max_pixels: u64::from(self.config.texture_side).pow(2),
                max_edges: 65536,
                max_curve_steps: 16,
            },
        )
        .map_err(graphics)
    }

    /// Deterministic bounded pump. Visible wins over predicted; then ETA,
    /// projected area and stable key. A request never evicts a higher-ranked
    /// texture. Failures of malformed requests are returned explicitly.
    pub fn pump(&mut self, demands: &[Demand]) -> Result<Stats, Error> {
        if demands.len() > MAX_DEMANDS {
            return Err(Error::BadRequest);
        }
        let mut rank = BTreeMap::new();
        for d in demands {
            let count = match self.sources.get(&d.key.asset).ok_or(Error::UnknownAsset)? {
                Source::Gva(_) => 0,
                Source::Gvi(_, _, n) => *n,
            };
            if d.key.state.len() != count {
                return Err(Error::BadRequest);
            }
            let priority = (!d.visible, d.eta_frames, std::cmp::Reverse(d.screen_pixels));
            rank.entry(d.key.clone())
                .and_modify(|p| {
                    if priority < *p {
                        *p = priority
                    }
                })
                .or_insert(priority);
        }
        let mut order: Vec<_> = rank.iter().map(|(k, p)| (*p, k)).collect();
        order.sort_unstable();
        let mut attempts = 0;
        self.stats.deferred = 0;
        for (priority, key) in order {
            if self.textures.contains_key(key) {
                continue;
            }
            if attempts == self.config.conversions_per_pump {
                self.stats.deferred += 1;
                continue;
            }
            // Conservative square upper bound; no decode/eviction if this
            // request cannot win capacity under the admitted policy.
            let reserve = self.config.texture_side as usize * self.config.texture_side as usize * 4;
            let mut victims: Vec<_> = self
                .textures
                .iter()
                .filter_map(|(k, v)| {
                    let other = rank.get(k).map(|p| (*p, k.clone()));
                    match other {
                        Some(ref r) if (r.0, &r.1) <= (priority, key) => None,
                        _ => Some((other, k.clone(), v.rgba.len())),
                    }
                })
                .collect();
            victims.sort_unstable_by(|a, b| match (&a.0, &b.0) {
                (Some(ar), Some(br)) => br.cmp(ar),
                _ => a.0.cmp(&b.0).then_with(|| a.1.cmp(&b.1)),
            });
            let mut free = self.config.resident_bytes - self.stats.resident_bytes;
            let mut n = 0;
            while free < reserve && n < victims.len() {
                free += victims[n].2;
                n += 1;
            }
            if free < reserve {
                self.stats.deferred += 1;
                continue;
            }
            attempts += 1;
            let image = self.raster(key)?;
            let need = image.rgba.len();
            if need > reserve {
                return Err(Error::Budget);
            }
            for (_, victim, _) in victims {
                if need <= self.config.resident_bytes - self.stats.resident_bytes {
                    break;
                }
                let old = self.textures.remove(&victim).expect("unique victim");
                self.stats.resident_bytes -= old.rgba.len();
                self.stats.evicted += 1;
            }
            self.stats.resident_bytes += need;
            self.stats.rasterized += 1;
            self.textures.insert(key.clone(), image);
        }
        Ok(self.stats)
    }
}

/// Asset-space geometry stays borrowed. Position injection is a visual
/// translation only; it never modifies collider, world or mesh data.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Placement([f32; 3]);
impl Placement {
    pub fn new(anchor: [f32; 3], local_offset: [f32; 3]) -> Result<Self, Error> {
        let translation = std::array::from_fn(|i| anchor[i] + local_offset[i]);
        if !translation
            .iter()
            .all(|v| v.is_finite() && v.abs() <= 1_000_000.0)
        {
            return Err(Error::BadGeometry);
        }
        Ok(Self(translation))
    }
    pub fn translation(self) -> [f32; 3] {
        self.0
    }
    pub fn position(self, local: [f32; 3]) -> Result<[f32; 3], Error> {
        Ok(Self::new(self.0, local)?.translation())
    }
}

/// Canonical formats for callers cooking or testing assets offline.
pub mod codecs {
    pub use goya_graphics_ir as ir;
    pub use goya_gva as gva;
    pub use goya_gvi as gvi;
}

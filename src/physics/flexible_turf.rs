//! Rooted, individually indexed grass leaves. Local contact approximation,
//! not a blade-by-blade solver for the entire field or a soil constitutive model.
use super::surface_contact::{HorizontalSurface, SurfaceError};
use crate::geometry3d::Point3D as V;
use std::collections::HashMap;
#[path = "adaptive_turf.rs"]
mod adaptive_turf;
use adaptive_turf::ActiveZones;
#[path = "stitched_turf.rs"]
mod stitched_turf;
pub use adaptive_turf::{AdaptiveStats, FootProxy};
pub use stitched_turf::{STITCH_DEPTH_M, STITCH_SITES, STITCH_SPACING_M};
#[path = "worn_turf.rs"]
mod worn_turf;
pub use worn_turf::{
    BallSpin, SurfaceEnvironment, SurfaceRegime, WearField, WearResponse, WearSample,
};

pub const CELL_M: f32 = 0.003;
const PATCH_SIDE: u32 = 4;
const BEND_FRACTIONS: [f32; 4] = [0.0, 0.10, 0.27, 0.52];
const NX: u32 = 35_000;
const NY: u32 = 22_664;
const ROOT_X: f32 = -52.5;
const ROOT_Y: f32 = -33.996;
const HISTORY_CAP: usize = 100_000;
const HISTORY_TICKS: u64 = 24;
const MAX_RADIUS: f32 = 0.15;
const MAX_STEP: f32 = 0.75;

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum GrassProfile {
    Dry,
    Damp,
    Wet,
    Soaked,
    StitchedHybrid,
    Short,
    Long,
}
impl GrassProfile {
    pub fn name(self) -> &'static str {
        match self {
            Self::Dry => "dry",
            Self::Damp => "damp",
            Self::Wet => "wet",
            Self::Soaked => "soaked",
            Self::StitchedHybrid => "stitched-hybrid",
            Self::Short => "short",
            Self::Long => "long",
        }
    }
    fn height(self) -> (f32, f32) {
        match self {
            Self::Short => (0.020, 0.023),
            Self::Long => (0.027, 0.030),
            _ => (0.022, 0.028),
        }
    }
    // Explicit experimental hypotheses, not measurements of wet leaves.
    fn moisture(self) -> u8 {
        match self {
            Self::Damp => 1,
            Self::Wet => 2,
            Self::Soaked => 3,
            _ => 0,
        }
    }
    fn stiffness_scale(self) -> f32 {
        1.0 - 0.2 * self.moisture() as f32 / 3.0
    }
    fn friction_scale(self) -> f32 {
        1.0 - 0.32 * self.moisture() as f32 / 3.0
    }
    fn relaxation(self) -> f32 {
        0.026 + 0.011 * self.moisture() as f32 / 3.0
    }
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Blade {
    pub id: u32,
    pub root_m: V,
    pub length_m: f32,
    pub width_m: f32,
    pub thickness_m: f32,
    pub young_pa: f32,
    pub rest_tip_m: V,
    pub anchor_depth_m: f32,
    /// Effective root rotational stiffness for elastic root compliance.
    pub root_rotational_nm_per_rad: f32,
}
impl Blade {
    pub fn tip_stiffness_n_per_m(&self) -> f32 {
        let l = self.length_m;
        let second_moment = self.width_m * self.thickness_m.powi(3) / 12.0;
        // A root torsion spring in series with a rectangular Euler–Bernoulli beam.
        1.0 / (l.powi(3) / (3.0 * self.young_pa * second_moment)
            + l * l / self.root_rotational_nm_per_rad)
    }
}

#[derive(Clone, Copy)]
struct Bend {
    amount_m: f32,
    tick: u64,
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub enum GrassMode {
    Palette64,
    BladeReference,
    Adaptive,
}
impl GrassMode {
    pub fn name(self) -> &'static str {
        match self {
            Self::Palette64 => "palette64",
            Self::BladeReference => "blade-reference",
            Self::Adaptive => "adaptive",
        }
    }
}

#[derive(Clone, Copy, Debug, Eq, PartialEq)]
pub struct GrassState(u8);
impl GrassState {
    pub const COUNT: u8 = 64;
    pub const fn from_id(id: u8) -> Option<Self> {
        if id < Self::COUNT {
            Some(Self(id))
        } else {
            None
        }
    }
    pub const fn id(self) -> u8 {
        self.0
    }
    pub const fn height(self) -> u8 {
        self.0 >> 4
    }
    pub const fn moisture(self) -> u8 {
        (self.0 >> 2) & 3
    }
    pub const fn bend(self) -> u8 {
        self.0 & 3
    }
    const fn pack(height: u8, moisture: u8, bend: u8) -> Self {
        Self(height * 16 + moisture * 4 + bend)
    }
}

#[derive(Clone, Copy)]
struct PackedBend {
    state: GrassState,
    tick: u32,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TurfStep {
    pub candidate_units: u32,
    pub contacting_units: u32,
    pub updated_units: u32,
    pub support_touch: bool,
    pub normal_impulse_ns: f32,
    pub drag_impulse_ns: f32,
    pub max_bend_m: f32,
    pub stitch_contacts: u32,
    pub stitch_drag_request_ns: f32,
    pub wear: WearResponse,
}
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct TurfStats {
    pub steps: u64,
    pub active_steps: u64,
    pub candidates: u64,
    pub contacts: u64,
    pub updates: u64,
    pub max_contacts_per_step: u32,
    pub peak_history: usize,
    pub normal_ns: f64,
    pub drag_ns: f64,
    pub max_bend_m: f32,
    pub stitch_contacts: u64,
    pub stitch_drag_request_ns: f64,
    pub wear_contact_steps: u64,
    pub wear_roll_loss_ns: f64,
    pub wear_sliding_ns: f64,
    pub wear_rough_steps: u64,
    pub wear_rebound_steps: u64,
    pub wear_regime_steps: u64,
    pub wear_rolling_scale_sum: f64,
}

pub struct FlexibleTurf {
    seed: u64,
    profile: GrassProfile,
    ground: HorizontalSurface,
    tick: u64,
    bends: HashMap<u32, Bend>,
    tiles: HashMap<u32, PackedBend>,
    mode: GrassMode,
    stats: TurfStats,
    adaptive: ActiveZones,
}

fn finite(p: V) -> bool {
    [p.x, p.y, p.z].into_iter().all(f32::is_finite)
}
fn mix(x: u64) -> u64 {
    let x = (x ^ (x >> 30)).wrapping_mul(0xbf58476d1ce4e5b9);
    let x = (x ^ (x >> 27)).wrapping_mul(0x94d049bb133111eb);
    x ^ (x >> 31)
}
fn unit(x: u64, offset: u32) -> f32 {
    ((x >> offset) & 1023) as f32 * (1.0 / 1023.0)
}
fn squared(v: V) -> f32 {
    v.dot(&v)
}

impl FlexibleTurf {
    pub const REPRESENTED_BLADES: u64 = NX as u64 * NY as u64;
    pub const REPRESENTED_PATCHES: u64 = (NX / PATCH_SIDE) as u64 * (NY / PATCH_SIDE) as u64;

    pub fn new(seed: u64, profile: GrassProfile, ground: HorizontalSurface) -> Self {
        Self::with_mode(seed, profile, ground, GrassMode::Palette64)
    }
    pub fn with_mode(
        seed: u64,
        profile: GrassProfile,
        ground: HorizontalSurface,
        mode: GrassMode,
    ) -> Self {
        Self {
            seed,
            profile,
            ground,
            tick: 0,
            bends: HashMap::new(),
            tiles: HashMap::new(),
            mode,
            stats: TurfStats::default(),
            adaptive: ActiveZones::default(),
        }
    }
    pub fn mode(&self) -> GrassMode {
        self.mode
    }
    pub fn represented_patches(&self) -> u64 {
        if self.mode != GrassMode::BladeReference {
            Self::REPRESENTED_PATCHES
        } else {
            0
        }
    }
    pub fn history_payload_bytes(&self) -> usize {
        self.tiles.len() * std::mem::size_of::<PackedBend>()
            + self.bends.len() * std::mem::size_of::<Bend>()
    }
    fn tile_descriptor(&self, x: u32, y: u32) -> (Blade, GrassState) {
        let mut blade = self.blade_at(x * PATCH_SIDE + 2, y * PATCH_SIDE + 2);
        let mut root = blade.root_m;
        root.x -= CELL_M * 0.5;
        root.y -= CELL_M * 0.5;
        let tag = mix(self.seed ^ u64::from(blade.id));
        let height = (tag & 3) as u8;
        let assigned_moisture = self.profile.moisture();
        let state = GrassState::pack(height, assigned_moisture, 0);
        let (lo, hi) = self.profile.height();
        let len = lo + (hi - lo) * (height as f32 + 0.5) / 4.0;
        blade.rest_tip_m = root + (blade.rest_tip_m - blade.root_m) * (len / blade.length_m);
        blade.root_m = root;
        blade.length_m = len;
        blade.width_m = 0.00165;
        blade.thickness_m = 0.000246; // approximately the cubic-mean reference thickness.
        blade.young_pa = 0.35e9 * (1.0 - 0.2 * assigned_moisture as f32 / 3.0);
        blade.root_rotational_nm_per_rad = 0.001 * blade.anchor_depth_m / 0.065;
        (blade, state)
    }
    fn quantize_bend(&self, id: u32, fraction: f32) -> u8 {
        let sample = unit(
            mix(u64::from(id) ^ self.seed ^ self.tick.rotate_left(32)),
            0,
        );
        for index in 0..3 {
            if fraction <= BEND_FRACTIONS[index + 1] {
                let blend = ((fraction - BEND_FRACTIONS[index])
                    / (BEND_FRACTIONS[index + 1] - BEND_FRACTIONS[index]))
                    .max(0.0);
                return index as u8 + u8::from(sample < blend);
            }
        }
        3
    }
    pub fn profile(&self) -> GrassProfile {
        self.profile
    }
    pub fn stats(&self) -> TurfStats {
        self.stats
    }
    pub fn blade(&self, id: u32) -> Option<Blade> {
        if u64::from(id) >= Self::REPRESENTED_BLADES {
            return None;
        }
        Some(self.blade_at(id % NX, id / NX))
    }
    fn blade_at(&self, x: u32, y: u32) -> Blade {
        let id = y * NX + x;
        // This seed mixer is intentionally modular. Debug and release
        // must select the same blade traits even near the far touchline.
        let a = mix(self.seed.wrapping_add(u64::from(id).wrapping_mul(0x0019_ca25_8f13)));
        let b = mix(a ^ 0x7c8a_09b5_273e_c4d1);
        let root = V::new(
            ROOT_X + (x as f32 + 0.1 + unit(a, 0) * 0.8) * CELL_M,
            ROOT_Y + (y as f32 + 0.1 + unit(a, 10) * 0.8) * CELL_M,
            0.0,
        );
        let (lo, hi) = self.profile.height();
        let length = lo + (hi - lo) * unit(a, 20);
        // Tilt bounds: approx 0–21 degrees. Length and vertical height differ.
        let lean_x = length * 0.26 * (2.0 * unit(a, 30) - 1.0);
        let lean_y = length * 0.26 * (2.0 * unit(a, 40) - 1.0);
        let height = (length * length - lean_x * lean_x - lean_y * lean_y).sqrt();
        let anchor_depth_m = 0.050 + unit(b, 20) * 0.035;
        Blade {
            id,
            root_m: root,
            length_m: length,
            width_m: 0.0014 + unit(a, 50) * 0.0005,
            thickness_m: 0.00018 + unit(b, 0) * 0.00012,
            young_pa: (0.15e9 + unit(b, 10) * 0.4e9) * self.profile.stiffness_scale(),
            rest_tip_m: root + V::new(lean_x, lean_y, height),
            anchor_depth_m,
            root_rotational_nm_per_rad: (0.0003 + unit(b, 30) * 0.0015) * anchor_depth_m / 0.065,
        }
    }
    /// Residual deflection decays to zero even while a blade is not visited.
    /// `dt` is the same fixed step used for the latest ball query.
    pub fn residual_bend_m(&self, id: u32, dt: f32) -> f32 {
        self.bends.get(&id).map_or(0.0, |b| {
            b.amount_m * (-((self.tick - b.tick) as f32) * dt / self.profile.relaxation()).exp()
        })
    }

    /// Resolve one ball step at fixed dt: from integrated state, estimate local
    /// canopy impulse, then resolve the separate ground support. Each visited
    /// root has a unique stable ID. Iteration follows lattice order to keep
    /// floating-point accumulation independent of hash table iteration.
    /// Typical football domain: radius <=0.15 m, step <=0.75 m, 30–1000 Hz.
    pub fn resolve_sphere(
        &mut self,
        prev: V,
        position: &mut V,
        velocity: &mut V,
        radius: f32,
        mass: f32,
        dt: f32,
    ) -> Result<TurfStep, SurfaceError> {
        self.resolve_sphere_with_proxies(prev, position, velocity, radius, mass, dt, &[])
    }

    /// Resolve the ball and an optional batch of actor support-foot proxies.
    /// Non-adaptive modes only accept an empty batch.
    pub fn resolve_sphere_with_proxies(
        &mut self,
        prev: V,
        position: &mut V,
        velocity: &mut V,
        radius: f32,
        mass: f32,
        dt: f32,
        feet: &[FootProxy],
    ) -> Result<TurfStep, SurfaceError> {
        self.resolve_sphere_with_material(prev, position, velocity, radius, mass, dt, feet, None)
    }

    /// Read-only wear/ambient-moisture comparison with unchanged default path.
    pub fn resolve_sphere_with_material(
        &mut self,
        prev: V,
        position: &mut V,
        velocity: &mut V,
        radius: f32,
        mass: f32,
        dt: f32,
        feet: &[FootProxy],
        wear: Option<&dyn WearField>,
    ) -> Result<TurfStep, SurfaceError> {
        self.resolve_sphere_with_material_and_spin(
            prev, position, velocity, radius, mass, dt, feet, wear, None,
        )
    }

    /// Optional three-axis ball spin for true slip. If spin is unavailable,
    /// use limited landing-only skid instead of applying kinetic friction
    /// to every rolling tick. Spin is changed only with a supplied material.
    pub fn resolve_sphere_with_material_and_spin(
        &mut self,
        prev: V,
        position: &mut V,
        velocity: &mut V,
        radius: f32,
        mass: f32,
        dt: f32,
        feet: &[FootProxy],
        wear: Option<&dyn WearField>,
        spin: Option<&mut BallSpin>,
    ) -> Result<TurfStep, SurfaceError> {
        if !finite(prev)
            || !finite(*position)
            || !finite(*velocity)
            || !(0.01..=MAX_RADIUS).contains(&radius)
            || !mass.is_finite()
            || mass <= 0.0
            || !(0.001..=1.0 / 30.0).contains(&dt)
            || squared(*position - prev) > MAX_STEP * MAX_STEP
            || spin.as_ref().is_some_and(|s| {
                !finite(s.omega_rad_s) || !(0.20..=1.0).contains(&s.inertia_over_mass_radius_sq)
            })
            || feet.len() > 23
            || self.mode != GrassMode::Adaptive && !feet.is_empty()
            || feet.iter().any(|f| {
                !finite(f.point_m)
                    || !finite(f.forward_xy)
                    || !(0.0..=1.0).contains(&f.load)
                    || !(0.98..=1.02).contains(&squared(f.forward_xy))
                    || f.forward_xy.z != 0.0
            })
        {
            return Err(SurfaceError::InvalidStep);
        }
        self.tick += 1;
        if self.mode == GrassMode::Adaptive {
            self.adaptive_foot_step(feet, prev, *position, radius, dt);
        } else if self.tick % HISTORY_TICKS == 0 {
            self.bends
                .retain(|_, b| self.tick - b.tick <= HISTORY_TICKS);
            self.tiles
                .retain(|_, b| (self.tick as u32).wrapping_sub(b.tick) <= HISTORY_TICKS as u32);
        }
        let mut result = TurfStep::default();
        let mut normal = 0.0;
        let mut drag = 0.0;
        let speed = V::new(velocity.x, velocity.y, 0.0).length();
        let travel = if speed > 1e-6 {
            V::new(velocity.x / speed, velocity.y / speed, 0.0)
        } else {
            V::zero()
        };

        // Discard the part of the trajectory that is too high to touch. Stop
        // the canopy sweep at ground height, not the integrated endpoint
        // beneath the ground. For previous penetration (teleport/restart),
        // the game should reset the body; we just clamp the sampled height.
        let canopy = self.profile.height().1;
        let top = radius + canopy;
        if prev.z.min(position.z) < top {
            let mut s = prev;
            let mut e = *position;
            let clip = |p: V, other: V, z: f32| -> V {
                let q = if (other.z - p.z).abs() > 1e-8 {
                    V::lerp(p, other, ((z - p.z) / (other.z - p.z)).clamp(0.0, 1.0))
                } else {
                    p
                };
                V::new(q.x, q.y, z)
            };
            if s.z > top {
                s = clip(s, e, top);
            }
            if e.z > top {
                e = clip(e, s, top);
            }
            if s.z < radius {
                s = clip(s, e, radius);
            }
            if e.z < radius {
                e = if s.z > radius + 0.001 {
                    clip(e, s, radius)
                } else {
                    V::new(e.x, e.y, radius)
                };
            }

            let effective_r = (radius * radius - (radius - canopy).max(0.0).powi(2)).sqrt() + 0.009;
            let palette = self.mode == GrassMode::Palette64;
            let divisor = if palette { PATCH_SIDE } else { 1 };
            let nx = NX / divisor;
            let ny = NY / divisor;
            let spacing = CELL_M * divisor as f32;
            let weight = (divisor * divisor) as f32;
            let coord = |v: f32, origin: f32, max: u32| {
                ((v - origin) / spacing).floor().clamp(0.0, max as f32) as u32
            };
            let x0 = coord(s.x.min(e.x) - effective_r, ROOT_X, nx);
            let x1 = coord(s.x.max(e.x) + effective_r, ROOT_X, nx - 1);
            let y0 = coord(s.y.min(e.y) - effective_r, ROOT_Y, ny);
            let y1 = coord(s.y.max(e.y) + effective_r, ROOT_Y, ny - 1);
            let path = e - s;
            let len2 = squared(path);
            let original_len2 = squared(*position - prev);
            let canopy_time_fraction = if original_len2 > 1e-10 && prev.z > radius + 0.001
                || original_len2 > 1e-10 && position.z > top
            {
                (len2 / original_len2).sqrt().min(1.0)
            } else {
                1.0
            };
            let radius2 = radius * radius;
            let relax = self.profile.relaxation();
            let friction_scale = self.profile.friction_scale();
            for y in y0..=y1 {
                for x in x0..=x1 {
                    result.candidate_units += 1;
                    let (blade, state) = if palette {
                        self.tile_descriptor(x, y)
                    } else {
                        (self.blade_at(x, y), GrassState(0))
                    };
                    // Capsule/swept-sphere broad contact with the unbent tip.
                    let rel = blade.rest_tip_m - s;
                    let t = if len2 > 1e-10 {
                        (rel.dot(&path) / len2).clamp(0.0, 1.0)
                    } else {
                        0.0
                    };
                    let d = s + path * t - blade.rest_tip_m;
                    let d2 = squared(d);
                    if d2 >= radius2 {
                        continue;
                    }
                    let overlap = (radius - d2.sqrt()).min(blade.length_m * 0.55);
                    let old = if self.mode == GrassMode::Adaptive {
                        self.read_adaptive_bend(blade, dt)
                    } else if palette {
                        self.tiles.get(&blade.id).map_or(0.0, |b| {
                            let idle =
                                (self.tick as u32).wrapping_sub(b.tick).saturating_sub(1) as f32;
                            BEND_FRACTIONS[b.state.bend() as usize]
                                * blade.length_m
                                * (-(idle * dt) / relax).exp()
                        })
                    } else {
                        self.bends.get(&blade.id).map_or(0.0, |b| {
                            let idle = self.tick.saturating_sub(b.tick + 1) as f32;
                            b.amount_m * (-(idle * dt) / relax).exp()
                        })
                    };
                    let d_eff = (overlap - old * 0.25).max(0.0);
                    let k = blade.tip_stiffness_n_per_m();
                    let dwell = if len2 > 1e-10 {
                        let projection = rel.dot(&path) / len2;
                        let radial2 = (squared(rel) - projection * projection * len2).max(0.0);
                        let half = ((radius2 - radial2).max(0.0) / len2).sqrt();
                        (projection + half).min(1.0) - (projection - half).max(0.0)
                    } else {
                        1.0
                    };
                    let local_dt = dt * canopy_time_fraction * dwell.clamp(0.0, 1.0);
                    // Exact overdamped relaxation for constant local load:
                    // x'=(target-x)/tau, no unstable explicit stiff spring.
                    let update = 1.0 - (-local_dt / relax).exp();
                    let next = old + (overlap - old) * update;
                    // Positive loading-rate term is dissipative. We do not
                    // return stored blade energy to the ball on unloading.
                    let loading = (next - old).max(0.0);
                    let leaf_impulse = k * (d_eff * local_dt + relax * loading * 0.2);
                    let lean = blade.rest_tip_m - blade.root_m;
                    let orientation = travel.dot(&lean) / blade.length_m;
                    let mu = friction_scale * (0.32 - 0.30 * orientation).clamp(0.18, 0.46);
                    normal += weight * leaf_impulse * (d.z / radius).clamp(0.0, 1.0);
                    drag += weight * leaf_impulse * mu;
                    result.contacting_units += 1;
                    result.max_bend_m = result.max_bend_m.max(next);
                    if self.mode == GrassMode::Adaptive {
                        if self.write_adaptive_bend(blade, next) {
                            result.updated_units += 1;
                        }
                    } else if palette {
                        if self.tiles.len() < HISTORY_CAP || self.tiles.contains_key(&blade.id) {
                            let packed = GrassState::pack(
                                state.height(),
                                state.moisture(),
                                self.quantize_bend(blade.id, next / blade.length_m),
                            );
                            self.tiles.insert(
                                blade.id,
                                PackedBend {
                                    state: packed,
                                    tick: self.tick as u32,
                                },
                            );
                            result.updated_units += 1;
                        }
                    } else if self.bends.len() < HISTORY_CAP || self.bends.contains_key(&blade.id) {
                        self.bends.insert(
                            blade.id,
                            Bend {
                                amount_m: next,
                                tick: self.tick,
                            },
                        );
                        result.updated_units += 1;
                    }
                }
            }
        }
        if self.profile == GrassProfile::StitchedHybrid {
            let stitched = stitched_turf::swept_stitches(self.seed, prev, *position, radius, dt);
            normal += stitched.normal_ns;
            drag += stitched.drag_ns;
            result.stitch_contacts = stitched.contacts;
            result.stitch_drag_request_ns = stitched.drag_ns;
            self.stats.stitch_contacts += u64::from(stitched.contacts);
            self.stats.stitch_drag_request_ns += f64::from(stitched.drag_ns);
        }
        let regime =
            wear.and_then(|field| worn_turf::regime_contact(field, prev, *position, radius));
        if let Some(dynamic) = regime {
            drag *= dynamic.rolling_scale;
        }
        // Canopy cannot by itself launch a ball, increase lateral speed, or
        // create a bounce from a stationary ball. Ground supports its load.
        result.normal_impulse_ns = normal.min((-velocity.z).max(0.0) * mass * 0.25);
        result.drag_impulse_ns = drag.min(speed * mass);
        velocity.z += result.normal_impulse_ns / mass;
        *velocity += travel * -(result.drag_impulse_ns / mass);
        let incoming_support = *velocity;
        let ground = regime.map_or(self.ground, |dynamic| {
            self.ground.scaled_rolling(dynamic.rolling_scale)
        });
        result.support_touch = ground
            .resolve_sphere(prev, position, velocity, radius, dt)?
            .is_some();
        if let Some(field) = wear {
            // A resting tangent is a supported material contact too, even
            // when the compatibility plane API sees no downward sweep.
            let resting =
                prev.z <= radius + 0.0005 && position.z <= radius + 0.0005 && velocity.z <= 0.0005;
            if result.support_touch || resting {
                result.wear = worn_turf::respond(
                    field,
                    prev,
                    *position,
                    incoming_support,
                    velocity,
                    radius,
                    mass,
                    dt,
                    spin,
                    regime,
                );
                if let Some(scale) = result.wear.regime_rolling_scale {
                    self.stats.wear_regime_steps += 1;
                    self.stats.wear_rolling_scale_sum += f64::from(scale);
                }
                self.stats.wear_contact_steps += 1;
                self.stats.wear_roll_loss_ns += f64::from(result.wear.rolling_loss_ns);
                self.stats.wear_sliding_ns += f64::from(result.wear.sliding_ns);
                self.stats.wear_rough_steps += u64::from(result.wear.rough_turn_radians != 0.0);
                self.stats.wear_rebound_steps += u64::from(result.wear.rebound_changed);
            }
        }
        if self.mode == GrassMode::Adaptive {
            self.finish_adaptive_step();
        }
        self.stats.steps += 1;
        self.stats.active_steps += u64::from(result.contacting_units > 0);
        self.stats.candidates += u64::from(result.candidate_units);
        self.stats.contacts += u64::from(result.contacting_units);
        self.stats.updates += u64::from(result.updated_units);
        self.stats.peak_history = self
            .stats
            .peak_history
            .max(self.bends.len() + self.tiles.len());
        self.stats.max_contacts_per_step = self
            .stats
            .max_contacts_per_step
            .max(result.contacting_units);
        self.stats.normal_ns += f64::from(result.normal_impulse_ns);
        self.stats.drag_ns += f64::from(result.drag_impulse_ns);
        self.stats.max_bend_m = self.stats.max_bend_m.max(result.max_bend_m);
        Ok(result)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn turf() -> FlexibleTurf {
        FlexibleTurf::with_mode(
            27,
            GrassProfile::Dry,
            HorizontalSurface::new(0.0, 0.56, 0.7, 0.25).unwrap(),
            GrassMode::BladeReference,
        )
    }

    #[test]
    fn all_64_palette_ids_roundtrip_and_live_state_is_local() {
        for id in 0..64 {
            let state = GrassState::from_id(id).unwrap();
            assert_eq!(
                GrassState::pack(state.height(), state.moisture(), state.bend()).id(),
                id
            );
        }
        assert!(GrassState::from_id(64).is_none());
        let mut t = FlexibleTurf::new(
            27,
            GrassProfile::Dry,
            HorizontalSurface::new(0.0, 0.56, 0.7, 0.25).unwrap(),
        );
        let from = V::new(0.0, 0.0, 0.11);
        let mut p = V::new(0.07, 0.0, 0.108);
        let mut v = V::new(4.2, 0.0, -0.16);
        let hit = t
            .resolve_sphere(from, &mut p, &mut v, 0.11, 0.43, 1.0 / 60.0)
            .unwrap();
        assert!(hit.contacting_units > 0 && hit.contacting_units < 500);
        assert!(t.bends.is_empty() && !t.tiles.is_empty());
        assert_eq!(t.tiles.len(), hit.updated_units as usize);
        for _ in 0..48 {
            let airborne = V::new(0.0, 0.0, 2.0);
            let mut end = airborne;
            let mut vel = V::zero();
            t.resolve_sphere(airborne, &mut end, &mut vel, 0.11, 0.43, 1.0 / 60.0)
                .unwrap();
        }
        assert!(
            t.tiles.is_empty(),
            "old packed state must not fill the pitch cache"
        );
    }

    #[test]
    fn reproducible_stable_unique_ids() {
        let a = turf();
        let b = turf();
        let ids = [
            0,
            NX - 1,
            NX,
            NX + 1,
            FlexibleTurf::REPRESENTED_BLADES as u32 - 1,
        ];
        for id in ids {
            let da = a.blade(id).unwrap();
            assert_eq!(da, b.blade(id).unwrap());
            assert_eq!(da.id, id);
            assert!(da.tip_stiffness_n_per_m() > 0.0);
            assert!((0.022..=0.028).contains(&da.length_m));
        }
        assert_ne!(a.blade(NX), a.blade(NX + 1));
        assert!(a.blade(FlexibleTurf::REPRESENTED_BLADES as u32).is_none());
    }

    #[test]
    fn grass_contact_dissipates_motion_and_deflection_recovers() {
        let mut t = turf();
        let dt = 1.0 / 60.0;
        let r = 0.11;
        let prev = V::new(0.0, 0.0, r);
        let mut p = prev + V::new(4.0 * dt, 0.0, -0.002);
        let mut v = V::new(4.0, 0.0, -0.16);
        let e0 = squared(v);
        let measured = t.resolve_sphere(prev, &mut p, &mut v, r, 0.43, dt).unwrap();
        assert!(measured.contacting_units > 0);
        assert_eq!(measured.contacting_units, measured.updated_units);
        assert!(measured.candidate_units > measured.contacting_units);
        assert!(measured.normal_impulse_ns > 0.0 && measured.drag_impulse_ns > 0.0);
        assert!(squared(v) < e0 && v.x > 0.0 && v.z == 0.0);
        let id = *t.bends.keys().next().unwrap();
        let initial = t.residual_bend_m(id, dt);
        assert!(initial > 0.0);
        for _ in 0..12 {
            let off = V::new(0.0, 0.0, 2.0);
            let mut end = off;
            let mut no_v = V::zero();
            let air = t
                .resolve_sphere(off, &mut end, &mut no_v, r, 0.43, dt)
                .unwrap();
            assert_eq!(air.candidate_units, 0);
        }
        assert!(t.residual_bend_m(id, dt) < 0.01 * initial);
    }

    #[test]
    fn rejects_oversized_teleport_and_timestep() {
        let mut t = turf();
        let mut p = V::new(5.0, 0.0, 0.11);
        let mut v = V::zero();
        assert!(
            t.resolve_sphere(V::zero(), &mut p, &mut v, 0.11, 0.43, 1.0 / 60.0)
                .is_err()
        );
        assert!(
            t.resolve_sphere(p, &mut p, &mut v, 0.11, 0.43, -1.0)
                .is_err()
        );
        assert_eq!(t.stats().steps, 0);
    }
}

//! Moving contact windows for the full-detail turf path.
//! Loaded as a child of flexible_turf; private state is shared with the ball.
use super::*;
use std::collections::BTreeMap;

const PATCH_SPACING: f32 = CELL_M * PATCH_SIDE as f32;
const PATCH_NX: u32 = NX / PATCH_SIDE;
const PATCH_NY: u32 = NY / PATCH_SIDE;
const RELEASE: u64 = 4;
const PACKED_KEEP: u32 = 24;
const MAP_CAP: usize = 180_000;
const FOOT_RADIUS: f32 = 0.056;
const HANDOFF_BEND_FRACTIONS: [f32; 4] = [0.0, 0.025, 0.075, 0.18];

#[derive(Clone, Copy, Debug)]
pub struct FootProxy {
    pub point_m: V,
    pub forward_xy: V,
    /// Unitless procedural loading proxy. Not a pressure or player-force reading.
    pub load: f32,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct AdaptiveStats {
    pub frames: u64,
    pub max_proxies: usize,
    pub foot_contact_units: u64,
    pub ball_priority_patches: u64,
    pub overlap_merged_leaf_requests: u64,
    pub active_hits: u64,
    pub compressed_hits: u64,
    pub patches_released: u64,
    pub dropped_updates: u64,
    pub max_release_error_m: f32,
    pub peak_exact_leaves: usize,
    pub peak_exact_patches: usize,
    pub peak_compact_patches: usize,
    pub peak_foot_patches_per_step: usize,
    pub peak_foot_contacts_per_step: usize,
}

#[derive(Default)]
pub(super) struct ActiveZones {
    live_patch_deadline: HashMap<u32, u64>,
    /// One scheduled release per activation. Reschedule at due time only.
    expires: [Vec<u32>; RELEASE as usize + 1],
    stats: AdaptiveStats,
}

impl FlexibleTurf {
    pub fn adaptive_stats(&self) -> AdaptiveStats {
        self.adaptive.stats
    }
    fn patch_owner(id: u32) -> u32 {
        let x = id % NX;
        let y = id / NX;
        (y / PATCH_SIDE * PATCH_SIDE + 2) * NX + (x / PATCH_SIDE * PATCH_SIDE + 2)
    }
    fn patch_leaves(owner: u32) -> impl Iterator<Item = u32> {
        let x0 = owner % NX - 2;
        let y0 = owner / NX - 2;
        (0..PATCH_SIDE).flat_map(move |y| (0..PATCH_SIDE).map(move |x| (y0 + y) * NX + x0 + x))
    }
    pub(super) fn renew_patch(&mut self, id: u32) {
        if let Some(deadline) = self.adaptive.live_patch_deadline.get_mut(&id) {
            *deadline = self.tick + RELEASE;
            return;
        }
        let due = self.tick + RELEASE;
        self.adaptive.live_patch_deadline.insert(id, due);
        self.adaptive.expires[due as usize % (RELEASE as usize + 1)].push(id);
    }
    pub(super) fn read_adaptive_bend(&mut self, blade: Blade, dt: f32) -> f32 {
        if let Some(b) = self.bends.get(&blade.id) {
            self.adaptive.stats.active_hits += 1;
            let idle = self.tick.saturating_sub(b.tick + 1) as f32;
            return b.amount_m * (-(idle * dt) / self.profile.relaxation()).exp();
        }
        let owner = Self::patch_owner(blade.id);
        if let Some(code) = self.tiles.get(&owner) {
            let idle = (self.tick as u32).wrapping_sub(code.tick);
            if idle <= PACKED_KEEP {
                self.adaptive.stats.compressed_hits += 1;
                return HANDOFF_BEND_FRACTIONS[code.state.bend() as usize]
                    * blade.length_m
                    * (-(idle as f32 * dt) / self.profile.relaxation()).exp();
            }
        }
        0.0
    }
    pub(super) fn write_adaptive_bend(&mut self, blade: Blade, next: f32) -> bool {
        if self.bends.len() >= MAP_CAP && !self.bends.contains_key(&blade.id) {
            self.adaptive.stats.dropped_updates += 1;
            return false;
        }
        self.bends.insert(
            blade.id,
            Bend {
                amount_m: next,
                tick: self.tick,
            },
        );
        self.renew_patch(Self::patch_owner(blade.id));
        true
    }
    fn release_due(&mut self, dt: f32) {
        if self.tick % 6 == 0 {
            let now = self.tick as u32;
            self.tiles
                .retain(|_, v| now.wrapping_sub(v.tick) <= PACKED_KEEP);
        }
        let slot = self.tick as usize % (RELEASE as usize + 1);
        let due = std::mem::take(&mut self.adaptive.expires[slot]);
        for owner in due {
            let Some(&deadline) = self.adaptive.live_patch_deadline.get(&owner) else {
                continue;
            };
            if deadline > self.tick {
                self.adaptive.expires[deadline as usize % (RELEASE as usize + 1)].push(owner);
                continue;
            }
            self.adaptive.live_patch_deadline.remove(&owner);
            let mut sum = 0.0;
            let mut count = 0u32;
            // Sorted local order gives repeatable packed means.
            for id in Self::patch_leaves(owner) {
                if let Some(b) = self.bends.remove(&id) {
                    let idle = (self.tick - b.tick) as f32;
                    sum += b.amount_m * (-(idle * dt) / self.profile.relaxation()).exp();
                    count += 1;
                }
            }
            self.adaptive.stats.patches_released += 1;
            if count == 0 {
                continue;
            }
            let (desc, state) =
                self.tile_descriptor(owner % NX / PATCH_SIDE, owner / NX / PATCH_SIDE);
            let mean = sum / (PATCH_SIDE * PATCH_SIDE) as f32;
            let mut closest = 0;
            let mut error = f32::INFINITY;
            for (i, &f) in HANDOFF_BEND_FRACTIONS.iter().enumerate() {
                let d = (mean - f * desc.length_m).abs();
                if d < error {
                    closest = i;
                    error = d;
                }
            }
            self.adaptive.stats.max_release_error_m =
                self.adaptive.stats.max_release_error_m.max(error);
            if closest != 0 {
                self.tiles.insert(
                    owner,
                    PackedBend {
                        tick: self.tick as u32,
                        state: GrassState::pack(state.height(), state.moisture(), closest as u8),
                    },
                );
            } else {
                self.tiles.remove(&owner);
            }
        }
    }
    pub(super) fn adaptive_foot_step(
        &mut self,
        feet: &[FootProxy],
        prev: V,
        end: V,
        r: f32,
        dt: f32,
    ) {
        self.release_due(dt);
        self.adaptive.stats.frames += 1;
        self.adaptive.stats.max_proxies = self.adaptive.stats.max_proxies.max(feet.len());
        if feet.is_empty() {
            return;
        }
        let coord = |p: f32, origin: f32, n: u32| {
            ((p - origin) / PATCH_SPACING).floor().clamp(0.0, n as f32) as u32
        };
        // Bit union is canonical: every world patch runs once, even for
        // overlapping actors or a traversal across tile boundaries.
        let mut masks = BTreeMap::<u32, u32>::new();
        for (n, f) in feet.iter().enumerate() {
            if f.load <= 0.0 {
                continue;
            }
            let p = f.point_m;
            let x0 = coord(p.x - FOOT_RADIUS, ROOT_X, PATCH_NX);
            let x1 = coord(p.x + FOOT_RADIUS, ROOT_X, PATCH_NX - 1);
            let y0 = coord(p.y - FOOT_RADIUS, ROOT_Y, PATCH_NY);
            let y1 = coord(p.y + FOOT_RADIUS, ROOT_Y, PATCH_NY - 1);
            for y in y0..=y1 {
                for x in x0..=x1 {
                    *masks.entry(y * PATCH_NX + x).or_default() |= 1 << n;
                }
            }
        }
        self.adaptive.stats.peak_foot_patches_per_step = self
            .adaptive
            .stats
            .peak_foot_patches_per_step
            .max(masks.len());
        let ball_active = prev.z.min(end.z) <= r + self.profile.height().1;
        let reach = r + 0.018;
        // A conservative priority halo ensures no root receives a full proxy
        // foot step and a full ball step in the same tick.
        let ball_box = [
            prev.x.min(end.x) - reach,
            prev.x.max(end.x) + reach,
            prev.y.min(end.y) - reach,
            prev.y.max(end.y) + reach,
        ];
        let relax = 1.0 - (-dt / self.profile.relaxation()).exp();
        let mut contacted = 0usize;
        for (patch, mask) in masks {
            let (x, y) = (patch % PATCH_NX, patch / PATCH_NX);
            let px = ROOT_X + x as f32 * PATCH_SPACING;
            let py = ROOT_Y + y as f32 * PATCH_SPACING;
            if ball_active
                && px <= ball_box[1]
                && px + PATCH_SPACING >= ball_box[0]
                && py <= ball_box[3]
                && py + PATCH_SPACING >= ball_box[2]
            {
                self.adaptive.stats.ball_priority_patches += 1;
                continue;
            }
            let patch_center = (y * PATCH_SIDE + 2) * NX + x * PATCH_SIDE + 2;
            for id in Self::patch_leaves(patch_center) {
                // Cheap root center rejection before constructing the full leaf.
                let rx = ROOT_X + (id % NX) as f32 * CELL_M + CELL_M * 0.5;
                let ry = ROOT_Y + (id / NX) as f32 * CELL_M + CELL_M * 0.5;
                let mut force_proxy = 0.0f32;
                let mut overlaps = 0u64;
                let mut bits = mask;
                while bits != 0 {
                    let index = bits.trailing_zeros() as usize;
                    bits &= bits - 1;
                    let f = &feet[index];
                    let dx = rx - f.point_m.x;
                    let dy = ry - f.point_m.y;
                    let along = dx * f.forward_xy.x + dy * f.forward_xy.y;
                    let across = dx * f.forward_xy.y - dy * f.forward_xy.x;
                    let ell = (along / 0.047).powi(2) + (across / 0.026).powi(2);
                    if ell < 1.0 {
                        force_proxy = force_proxy.max((1.0 - ell).sqrt() * f.load);
                        overlaps += 1;
                    }
                }
                if overlaps == 0 {
                    continue;
                }
                self.adaptive.stats.overlap_merged_leaf_requests += overlaps - 1;
                let blade = self.blade_at(id % NX, id / NX);
                // Controlled kinematic deflection demand. Grass response is
                // solved; it is not a measured force applied back to a foot.
                let target = blade.length_m * 0.48 * force_proxy;
                let old = self.read_adaptive_bend(blade, dt);
                let k = blade.tip_stiffness_n_per_m();
                let stiffness_scale = (k / 0.025).sqrt().clamp(0.25, 2.0);
                let response = (relax * stiffness_scale).clamp(0.0, 1.0);
                let next = old + (target - old) * response;
                self.write_adaptive_bend(blade, next);
                contacted += 1;
            }
        }
        self.adaptive.stats.foot_contact_units += contacted as u64;
        self.adaptive.stats.peak_foot_contacts_per_step = self
            .adaptive
            .stats
            .peak_foot_contacts_per_step
            .max(contacted);
    }
    pub(super) fn finish_adaptive_step(&mut self) {
        self.adaptive.stats.peak_exact_leaves =
            self.adaptive.stats.peak_exact_leaves.max(self.bends.len());
        self.adaptive.stats.peak_exact_patches = self
            .adaptive
            .stats
            .peak_exact_patches
            .max(self.adaptive.live_patch_deadline.len());
        self.adaptive.stats.peak_compact_patches = self
            .adaptive
            .stats
            .peak_compact_patches
            .max(self.tiles.len());
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn field() -> FlexibleTurf {
        FlexibleTurf::with_mode(
            27,
            GrassProfile::Dry,
            HorizontalSurface::new(0.0, 0.56, 0.7, 0.25).unwrap(),
            GrassMode::Adaptive,
        )
    }
    fn foot(x: f32) -> FootProxy {
        FootProxy {
            point_m: V::new(x, 0.0, 0.0),
            forward_xy: V::new(1.0, 0.0, 0.0),
            load: 1.0,
        }
    }
    fn step(t: &mut FlexibleTurf, z: f32, feet: &[FootProxy]) -> TurfStep {
        let from = V::new(0.0, 0.0, z);
        let mut to = V::new(0.002, 0.0, z - 0.001);
        let mut v = V::new(0.12, 0.0, -0.06);
        t.resolve_sphere_with_proxies(from, &mut to, &mut v, 0.11, 0.43, 1.0 / 60.0, feet)
            .unwrap()
    }
    #[test]
    fn overlaps_do_not_double_bend_or_renew_per_leaf_twice() {
        let mut a = field();
        let mut b = field();
        step(&mut a, 1.0, &[foot(0.0)]);
        step(&mut b, 1.0, &[foot(0.0), foot(0.0)]);
        assert_eq!(
            a.adaptive_stats().foot_contact_units,
            b.adaptive_stats().foot_contact_units
        );
        assert_eq!(
            b.adaptive_stats().overlap_merged_leaf_requests,
            b.adaptive_stats().foot_contact_units
        );
        for (&id, deflect) in &a.bends {
            assert_eq!(b.bends[&id].amount_m, deflect.amount_m);
        }
    }
    #[test]
    fn ball_has_priority_and_keeps_one_ball_response() {
        let mut a = field();
        let mut b = field();
        let hit = step(&mut a, 0.11, &[]);
        let other = step(&mut b, 0.11, &[foot(0.0)]);
        assert_eq!(hit, other);
        assert!(b.adaptive_stats().ball_priority_patches > 0);
        assert_eq!(b.adaptive_stats().foot_contact_units, 0);
    }
    #[test]
    fn short_exit_keeps_exact_history_then_relaxes_and_packs() {
        let mut t = field();
        for _ in 0..8 {
            step(&mut t, 1.0, &[foot(0.0)]);
        }
        let n = t.bends.len();
        assert!(n > 0);
        step(&mut t, 1.0, &[]);
        assert_eq!(t.bends.len(), n);
        for _ in 0..4 {
            step(&mut t, 1.0, &[]);
        }
        assert!(t.bends.is_empty());
        assert!(t.adaptive_stats().patches_released > 0);
        assert!(t.adaptive_stats().max_release_error_m < 0.003);
        step(&mut t, 1.0, &[foot(0.0)]);
        assert!(t.bends.len() > 0);
        assert_eq!(t.adaptive_stats().dropped_updates, 0);
    }
    #[test]
    fn stored_nonzero_palette_rehydrates_and_decays() {
        let mut t = field();
        // A known nonzero compressed state ensures the rehydration path is
        // tested even when normal dry relaxation quantizes a release to zero.
        let blade = t.blade(NY / 2 * NX + NX / 2).unwrap();
        let owner = FlexibleTurf::patch_owner(blade.id);
        t.tiles.insert(
            owner,
            PackedBend {
                state: GrassState::pack(2, 0, 2),
                tick: 0,
            },
        );
        let a = t.read_adaptive_bend(blade, 1.0 / 60.0);
        t.tick = 2;
        let b = t.read_adaptive_bend(blade, 1.0 / 60.0);
        assert!(a > b && b > 0.0);
        assert_eq!(t.adaptive_stats().compressed_hits, 2);
    }
}

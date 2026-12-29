//! Optional world-space stadium wear sampling for ball/ground response.
use super::*;

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct WearSample {
    pub compaction_01: f32,
    pub exposure_01: f32,
    pub moisture_01: f32,
}

/// Continuous independent axes. Only standing-water depth uses physical units
/// (millimetres); all _01 inputs are model controls, not percentages by volume.
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct SurfaceEnvironment {
    pub leaf_wetness_01: f32,
    pub root_saturation_01: f32,
    pub standing_water_mm: f32,
    pub sward_loss_01: f32,
    pub roughness_01: f32,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SurfaceRegime {
    DryFirm,
    LeafWet,
    Soaked,
    StandingWater,
}
impl SurfaceRegime {
    pub const fn name(self) -> &'static str {
        match self {
            Self::DryFirm => "dry-firm",
            Self::LeafWet => "leaf-wet",
            Self::Soaked => "soaked",
            Self::StandingWater => "standing-water",
        }
    }
    pub fn from_name(s: &str) -> Option<Self> {
        match s {
            "dry-firm" => Some(Self::DryFirm),
            "leaf-wet" => Some(Self::LeafWet),
            "soaked" => Some(Self::Soaked),
            "standing-water" => Some(Self::StandingWater),
            _ => None,
        }
    }
    /// Controlled presets, not a rainfall-to-state conversion.
    pub fn environment(self, sward_loss_01: f32, roughness_01: f32) -> SurfaceEnvironment {
        let (leaf, root, water) = match self {
            Self::DryFirm => (0.0, 0.0, 0.0),
            Self::LeafWet => (0.78, 0.06, 0.0),
            Self::Soaked => (0.87, 0.86, 0.0),
            Self::StandingWater => (0.95, 1.0, 10.0),
        };
        SurfaceEnvironment {
            leaf_wetness_01: leaf,
            root_saturation_01: root,
            standing_water_mm: water,
            sward_loss_01,
            roughness_01,
        }
    }
}

/// Immutable material snapshot for a single physics tick. Implementations
/// should interpolate in world metres; do not rely on screen coordinates.
pub trait WearField {
    fn sample_at_m(&self, x_m: f32, y_m: f32) -> WearSample;
    /// None retains the original one-axis wear/ambient-moisture response.
    fn environment_at_m(&self, _x_m: f32, _y_m: f32) -> Option<SurfaceEnvironment> {
        None
    }
}

#[derive(Clone, Copy, Debug)]
pub struct BallSpin {
    /// World-axis angular velocity, rad/s. This is not LMA's legacy scalar.
    pub omega_rad_s: V,
    /// Approximate hollow sphere: 2/3. Solid sphere: 2/5.
    pub inertia_over_mass_radius_sq: f32,
}

#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct WearResponse {
    pub sampled_support: bool,
    pub regime_rolling_scale: Option<f32>,
    pub rolling_loss_ns: f32,
    pub sliding_ns: f32,
    pub rough_turn_radians: f32,
    pub rebound_changed: bool,
}

fn clean(v: f32) -> f32 {
    if v.is_finite() {
        v.clamp(0.0, 1.0)
    } else {
        0.0
    }
}
fn sample(field: &dyn WearField, p: V) -> WearSample {
    let f = field.sample_at_m(p.x, p.y);
    WearSample {
        compaction_01: clean(f.compaction_01),
        exposure_01: clean(f.exposure_01),
        moisture_01: clean(f.moisture_01),
    }
}

fn material_for_contact(field: &dyn WearField, prev: V, end: V, radius: f32) -> (V, WearSample) {
    let support_band = radius + 0.003;
    let from = if prev.z > support_band && end.z < prev.z {
        V::lerp(
            prev,
            end,
            ((prev.z - support_band) / (prev.z - end.z)).clamp(0.0, 1.0),
        )
    } else {
        prev
    };
    let mid = V::lerp(from, end, 0.5);
    let a = sample(field, from);
    let b = sample(field, mid);
    let c = sample(field, end);
    let weighted = |a, b, c| 0.25 * a + 0.5 * b + 0.25 * c;
    (
        mid,
        WearSample {
            compaction_01: weighted(a.compaction_01, b.compaction_01, c.compaction_01),
            exposure_01: weighted(a.exposure_01, b.exposure_01, c.exposure_01),
            moisture_01: weighted(a.moisture_01, b.moisture_01, c.moisture_01),
        },
    )
}

#[derive(Clone, Copy)]
pub(super) struct RegimeContact {
    mode: SurfaceEnvironment,
    pub rolling_scale: f32,
    slide_mu: f32,
    rebound_scale: f32,
    mid: V,
}
fn clean_environment(e: SurfaceEnvironment) -> SurfaceEnvironment {
    SurfaceEnvironment {
        leaf_wetness_01: clean(e.leaf_wetness_01),
        root_saturation_01: clean(e.root_saturation_01),
        standing_water_mm: if e.standing_water_mm.is_finite() {
            e.standing_water_mm.clamp(0.0, 15.0)
        } else {
            0.0
        },
        sward_loss_01: clean(e.sward_loss_01),
        roughness_01: clean(e.roughness_01),
    }
}
/// Query actual support-near route, not the whole airborne horizontal path.
/// Different environment providers may return None; an incomplete sample
/// deliberately uses the previous model rather than blending unrelated modes.
pub(super) fn regime_contact(
    field: &dyn WearField,
    prev: V,
    end: V,
    radius: f32,
) -> Option<RegimeContact> {
    if prev.z.min(end.z) > radius + 0.0005 {
        return None;
    }
    let band = radius + 0.003;
    let s = if prev.z > band && end.z < prev.z {
        V::lerp(
            prev,
            end,
            ((prev.z - band) / (prev.z - end.z)).clamp(0.0, 1.0),
        )
    } else {
        prev
    };
    let mid = V::lerp(s, end, 0.5);
    let b = clean_environment(field.environment_at_m(mid.x, mid.y)?);
    let a = clean_environment(field.environment_at_m(s.x, s.y)?);
    let c = clean_environment(field.environment_at_m(end.x, end.y)?);
    let blend = |a, b, c| 0.25 * a + 0.5 * b + 0.25 * c;
    let e = SurfaceEnvironment {
        leaf_wetness_01: blend(a.leaf_wetness_01, b.leaf_wetness_01, c.leaf_wetness_01),
        root_saturation_01: blend(
            a.root_saturation_01,
            b.root_saturation_01,
            c.root_saturation_01,
        ),
        standing_water_mm: blend(
            a.standing_water_mm,
            b.standing_water_mm,
            c.standing_water_mm,
        ),
        sward_loss_01: blend(a.sward_loss_01, b.sward_loss_01, c.sward_loss_01),
        roughness_01: blend(a.roughness_01, b.roughness_01, c.roughness_01),
    };
    let (_, wear) = material_for_contact(field, prev, end, radius);
    let (l, r, w, s, v) = (
        e.leaf_wetness_01,
        e.root_saturation_01,
        e.standing_water_mm / (e.standing_water_mm + 2.5),
        e.sward_loss_01,
        e.roughness_01,
    );
    let firm_compact = wear.compaction_01 * (1.0 - r);
    // Directional hypotheses, not coefficients fitted to stadium data.
    // Canopy slicking & tight/short cover oppose softness, roughness & ponding.
    let rolling_scale = (1.0 - 0.16 * l * (1.0 - r) - 0.20 * firm_compact - 0.12 * s
        + 0.34 * r
        + 0.35 * v
        + 0.65 * w)
        .clamp(0.55, 2.55);
    let slide_mu = (0.34 * (1.0 - 0.34 * l) + 0.05 * r + 0.08 * v - 0.10 * w).clamp(0.07, 0.57);
    // Light leaf wetness is deliberately a small normal-bounce perturbation.
    // Published *oblique total speed* ratios do not set this coefficient.
    let rebound_scale =
        (1.0 - 0.016 * l - 0.15 * r + 0.035 * firm_compact - 0.08 * w).clamp(0.76, 1.05);
    Some(RegimeContact {
        mode: e,
        rolling_scale,
        slide_mu,
        rebound_scale,
        mid,
    })
}

pub(super) fn respond(
    field: &dyn WearField,
    prev: V,
    position: V,
    incoming: V,
    velocity: &mut V,
    radius: f32,
    mass: f32,
    dt: f32,
    spin: Option<&mut BallSpin>,
    regime: Option<RegimeContact>,
) -> WearResponse {
    let (mid, w) = material_for_contact(field, prev, position, radius);
    let (e, c, h) = (w.exposure_01, w.compaction_01, w.moisture_01);
    // Provisional decomposition: surface slip, rolling deformation/abrasion,
    // and normal bounce are distinct model terms.
    let legacy = (
        (0.34 * (1.0 - 0.36 * h) + 0.09 * e * (1.0 - 0.4 * h)).clamp(0.05, 0.65),
        0.70 * e + 0.32 * c + 0.08 * h + 0.12 * e * h,
        (1.0 - 0.10 * e + 0.08 * c - 0.04 * h).clamp(0.78, 1.08),
    );
    let (mu, rolling_mps2, rebound_scale) =
        regime.map_or(legacy, |r| (r.slide_mu, 0.0, r.rebound_scale));
    let incident_vz = (-incoming.z).max(0.0);
    // Baseline support gives us an impulse proxy; it is not a pressure reading.
    let normal_ns = mass * (9.80665 * dt).max((velocity.z - incoming.z).max(0.0));
    let mut response = WearResponse {
        sampled_support: true,
        regime_rolling_scale: regime.map(|r| r.rolling_scale),
        ..WearResponse::default()
    };

    if let Some(s) = spin {
        let inertia = mass * radius * radius * s.inertia_over_mass_radius_sq;
        let slip = V::new(
            velocity.x - radius * s.omega_rad_s.y,
            velocity.y + radius * s.omega_rad_s.x,
            0.0,
        );
        let n = slip.length();
        if n > 1e-6 {
            let no_reverse = n / (1.0 / mass + radius * radius / inertia);
            let j = (mu * normal_ns).min(no_reverse);
            let impulse = slip * (-j / n);
            *velocity += impulse * (1.0 / mass);
            s.omega_rad_s += V::new(radius * impulse.y, -radius * impulse.x, 0.0) * (1.0 / inertia);
            response.sliding_ns = j;
        }
    } else if incident_vz > 0.7 {
        // No spin evidence: bounded translational skid proxy at a landing;
        // ordinary grounded motion is not assumed to slide indefinitely.
        let planar = V::new(velocity.x, velocity.y, 0.0);
        let speed = planar.length();
        let j = (0.25 * mu * normal_ns).min(speed * mass);
        if speed > 1e-6 {
            *velocity += planar * (-j / (mass * speed));
            response.sliding_ns = j;
        }
    }

    let planar = V::new(velocity.x, velocity.y, 0.0);
    let speed = planar.length();
    if speed > 1e-6 {
        let j = (rolling_mps2 * dt * mass).min(speed * mass);
        *velocity += planar * (-j / (speed * mass));
        response.rolling_loss_ns = j;
        let rough = regime.map_or(e, |r| r.mode.roughness_01);
        if rough > 0.0 && speed > 0.25 {
            let side = V::new(-planar.y / speed, planar.x / speed, 0.0);
            let sample_rough = |p: V| match regime {
                Some(_) => field
                    .environment_at_m(p.x, p.y)
                    .map_or(rough, |x| clean(x.roughness_01)),
                None => sample(field, p).exposure_01,
            };
            let center = regime.map_or(mid, |r| r.mid);
            let l = sample_rough(center + side * 0.20);
            let r = sample_rough(center - side * 0.20);
            let turn = ((r - l) * rough * 0.045).clamp(-0.018, 0.018);
            let (s, c) = turn.sin_cos();
            let (x, y) = (velocity.x, velocity.y);
            velocity.x = x * c - y * s;
            velocity.y = x * s + y * c;
            response.rough_turn_radians = turn;
        }
    }
    if velocity.z > 0.0 && incident_vz > 0.0 {
        let next = (velocity.z * rebound_scale).min(incident_vz);
        response.rebound_changed = next != velocity.z;
        velocity.z = next;
    }
    response
}

#[cfg(test)]
mod tests {
    use super::*;
    struct Constant(WearSample);
    impl WearField for Constant {
        fn sample_at_m(&self, _: f32, _: f32) -> WearSample {
            self.0
        }
    }
    fn quick(field: &dyn WearField, v: &mut V, spin: Option<&mut BallSpin>) -> WearResponse {
        let p = V::new(0., 0., 0.11);
        let incoming = V::new(v.x, v.y, -0.16);
        respond(field, p, p, incoming, v, 0.11, 0.43, 1. / 60., spin, None)
    }
    struct Scale {
        leaf: f32,
        root: f32,
        film: f32,
        compaction: f32,
        sward: f32,
        rough: f32,
    }
    impl WearField for Scale {
        fn sample_at_m(&self, _: f32, _: f32) -> WearSample {
            WearSample {
                compaction_01: self.compaction,
                ..WearSample::default()
            }
        }
        fn environment_at_m(&self, x: f32, y: f32) -> Option<SurfaceEnvironment> {
            Some(SurfaceEnvironment {
                leaf_wetness_01: (self.leaf + 0.004 * x.abs()).min(1.0),
                root_saturation_01: self.root,
                standing_water_mm: self.film,
                sward_loss_01: self.sward,
                roughness_01: (self.rough + 0.001 * y).clamp(0., 1.),
            })
        }
    }
    fn scala(s: &Scale) -> RegimeContact {
        let p = V::new(0., 0., 0.11);
        regime_contact(s, p, p, 0.11).unwrap()
    }
    #[test]
    fn independent_scales_are_continuous_and_do_not_force_one_wet_wear_direction() {
        let mut s = Scale {
            leaf: 0.,
            root: 0.,
            film: 0.,
            compaction: 0.,
            sward: 0.,
            rough: 0.,
        };
        let dry = scala(&s);
        let mut last = dry.rolling_scale;
        for j in 1..=20 {
            s.leaf = j as f32 / 20.;
            let a = scala(&s);
            assert!(a.rolling_scale < last && last - a.rolling_scale < 0.01);
            last = a.rolling_scale;
        }
        let leaf = scala(&s);
        assert!(leaf.slide_mu < dry.slide_mu && leaf.rebound_scale > 0.97);
        s.root = 1.;
        assert!(scala(&s).rolling_scale > dry.rolling_scale);
        let saturated = scala(&s).rolling_scale;
        s.film = 0.001;
        assert!((scala(&s).rolling_scale - saturated).abs() < 0.001);
        s.film = 10.;
        assert!(scala(&s).rolling_scale > saturated);
        s = Scale {
            leaf: 0.,
            root: 0.,
            film: 0.,
            compaction: 0.8,
            sward: 0.7,
            rough: 0.,
        };
        assert!(scala(&s).rolling_scale < dry.rolling_scale);
        s.rough = 1.0;
        s.root = 0.8;
        assert!(scala(&s).rolling_scale > dry.rolling_scale);
        let p = V::new(-0.001, -0.001, 0.11);
        let q = V::new(0.001, 0.001, 0.11);
        let a = regime_contact(&s, p, p, 0.11).unwrap();
        let b = regime_contact(&s, q, q, 0.11).unwrap();
        assert!((a.rolling_scale - b.rolling_scale).abs() < 0.00001);
    }
    #[test]
    fn moisture_changes_slip_and_wear_changes_rolling() {
        let dry = Constant(WearSample::default());
        let wet = Constant(WearSample {
            moisture_01: 1.,
            ..WearSample::default()
        });
        let worn = Constant(WearSample {
            compaction_01: 0.7,
            exposure_01: 0.9,
            ..WearSample::default()
        });
        let mut d = V::new(5., 0., 0.);
        let mut w = d;
        let mut z = d;
        let m = BallSpin {
            omega_rad_s: V::zero(),
            inertia_over_mass_radius_sq: 2. / 3.,
        };
        let mut d_spin = m;
        let mut w_spin = m;
        let a = quick(&dry, &mut d, Some(&mut d_spin));
        let b = quick(&wet, &mut w, Some(&mut w_spin));
        let c = quick(&worn, &mut z, None);
        assert!(a.sliding_ns > b.sliding_ns && b.sliding_ns > 0.0);
        assert!(c.rolling_loss_ns > b.rolling_loss_ns && b.rolling_loss_ns > a.rolling_loss_ns);
        assert!(d.x >= 0.0 && d_spin.omega_rad_s.y > 0.0);
        let final_v2 = squared(d) + 2. / 3. * 0.11 * 0.11 * squared(d_spin.omega_rad_s);
        assert!(final_v2 < 25.0);
    }
    #[test]
    fn no_wear_opt_in_preserves_the_original_response() {
        let support = HorizontalSurface::new(0.0, 0.56, 0.7, 0.25).unwrap();
        let mut a = FlexibleTurf::new(27, GrassProfile::Dry, support);
        let mut b = FlexibleTurf::new(27, GrassProfile::Dry, support);
        let mut p = V::new(0.0, 0.0, 0.11);
        let mut v = V::new(4.0, 0.0, 0.0);
        let mut q = p;
        let mut w = v;
        for _ in 0..150 {
            let old = p;
            let old_b = q;
            v.z -= 9.80665 / 60.0;
            w.z -= 9.80665 / 60.0;
            p += v * (1.0 / 60.0);
            q += w * (1.0 / 60.0);
            let x = a
                .resolve_sphere(old, &mut p, &mut v, 0.11, 0.43, 1.0 / 60.0)
                .unwrap();
            let y = b
                .resolve_sphere_with_material(
                    old_b,
                    &mut q,
                    &mut w,
                    0.11,
                    0.43,
                    1.0 / 60.0,
                    &[],
                    None,
                )
                .unwrap();
            assert_eq!((p, v, x), (q, w, y));
        }
        assert_eq!(a.stats(), b.stats());
        assert_eq!(a.stats().wear_contact_steps, 0);
    }
    #[test]
    fn small_seam_step_has_no_material_discontinuity() {
        struct Seam;
        impl WearField for Seam {
            fn sample_at_m(&self, x: f32, y: f32) -> WearSample {
                WearSample {
                    exposure_01: (0.5 + x * 0.4 + y * 0.3).clamp(0., 1.),
                    ..WearSample::default()
                }
            }
        }
        let p = V::new(-0.001, 0., 0.11);
        let q = V::new(0.001, 0., 0.11);
        let mut a = V::new(5., 0., 0.);
        let mut b = a;
        let from = V::new(5., 0., -0.16);
        let a = respond(&Seam, p, p, from, &mut a, 0.11, 0.43, 1. / 60., None, None);
        let b = respond(&Seam, q, q, from, &mut b, 0.11, 0.43, 1. / 60., None, None);
        assert_ne!(a.rough_turn_radians, 0.0);
        assert!((a.rolling_loss_ns - b.rolling_loss_ns).abs() < 0.00001);
        assert!((a.rough_turn_radians - b.rough_turn_radians).abs() < 0.0001);
    }
}

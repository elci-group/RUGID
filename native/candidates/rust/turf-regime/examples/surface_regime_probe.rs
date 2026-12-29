use rugid::geometry3d::Point3D as V;
use rugid::physics::{
    flexible_turf::{
        BallSpin, FlexibleTurf, GrassProfile, SurfaceEnvironment, SurfaceRegime, WearField,
        WearSample,
    },
    surface_contact::HorizontalSurface,
};
const R: f32 = 0.11;
const M: f32 = 0.43;
const G: f32 = 9.80665;
struct Condition {
    env: SurfaceEnvironment,
    compaction: f32,
}
impl WearField for Condition {
    fn sample_at_m(&self, _: f32, _: f32) -> WearSample {
        WearSample {
            compaction_01: self.compaction,
            ..WearSample::default()
        }
    }
    fn environment_at_m(&self, _: f32, _: f32) -> Option<SurfaceEnvironment> {
        Some(self.env)
    }
}
fn main() {
    let mut conditions = vec![
        ("dry-firm", SurfaceRegime::DryFirm.environment(0., 0.), 0.0),
        ("leaf-wet", SurfaceRegime::LeafWet.environment(0., 0.), 0.0),
        ("soaked", SurfaceRegime::Soaked.environment(0., 0.), 0.0),
        (
            "standing-water",
            SurfaceRegime::StandingWater.environment(0., 0.),
            0.0,
        ),
        (
            "firm-thin-worn",
            SurfaceRegime::DryFirm.environment(0.75, 0.10),
            0.78,
        ),
        (
            "soft-rough-worn",
            SurfaceRegime::Soaked.environment(0.65, 0.80),
            0.52,
        ),
    ];
    for (j, name) in ["scale0", "scale1", "scale2", "scale3", "scale4"]
        .into_iter()
        .enumerate()
    {
        let q = j as f32 / 4.;
        // Deliberately vary both channels through intermediate states.
        conditions.push((
            name,
            SurfaceEnvironment {
                leaf_wetness_01: q,
                root_saturation_01: q.powi(4),
                standing_water_mm: 4.0 * (q - 0.70).max(0.),
                ..SurfaceEnvironment::default()
            },
            0.0,
        ));
    }
    println!(
        "case,fixture,hz,grass,leaf,root,water_mm,sward_loss,roughness,compaction,digest,distance_m,lateral_m,first_rebound_m,angled_speed_ratio,first_slide_ns,regime_contacts,mean_roll_scale"
    );
    for (name, env, compact) in conditions {
        for (fixture, hz, grass) in [
            ("ramp-equivalent", 60, GrassProfile::Dry),
            ("drop-2m", 60, GrassProfile::Dry),
            ("oblique-setup-a", 60, GrassProfile::Dry),
            ("ramp-heldout-short", 120, GrassProfile::Short),
            ("oblique-heldout-long", 120, GrassProfile::Long),
        ] {
            let dt = 1. / hz as f32;
            let inertia = 2. / 3.;
            // Ideal thin-shell kinetic equivalent of a 1.00 m vertical release.
            // Does not model actual ramp rails or concrete verification.
            let launch = (2. * G / (1. + inertia)).sqrt();
            let (mut p, mut v, spin) = match fixture {
                "drop-2m" => (V::new(0., 0., R + 2.), V::zero(), V::zero()),
                "oblique-setup-a" => (V::new(0., 0., 1.5), V::new(6.5, 0., -3.6), V::zero()),
                "oblique-heldout-long" => (
                    V::new(0., 0., 0.62),
                    V::new(8.5, 0., -2.7),
                    V::new(0., -6., 0.),
                ),
                _ => (
                    V::new(0., 0., R),
                    V::new(launch, 0., 0.),
                    V::new(0., launch / R, 0.),
                ),
            };
            let mut spin = BallSpin {
                omega_rad_s: spin,
                inertia_over_mass_radius_sq: inertia,
            };
            let field = Condition {
                env,
                compaction: compact,
            };
            let mut turf = FlexibleTurf::new(
                27,
                grass,
                HorizontalSurface::new(0., 0.56, 0.7, 0.25).unwrap(),
            );
            let mut ratio = 0.0f32;
            let mut impact = false;
            let mut rebound = 0.0f32;
            let mut rising = false;
            let mut first_slide = 0.0;
            let mut digest = 14695981039346656037u64;
            let mut steps = 0u32;
            for _ in 0..(12 * hz) {
                let prev = p;
                v.z -= G * dt;
                p += v * dt;
                let in_speed = v.length();
                let a = turf
                    .resolve_sphere_with_material_and_spin(
                        prev,
                        &mut p,
                        &mut v,
                        R,
                        M,
                        dt,
                        &[],
                        Some(&field),
                        Some(&mut spin),
                    )
                    .unwrap();
                if !impact && a.support_touch {
                    impact = true;
                    rising = v.z > 0.;
                    ratio = if in_speed > 0.0 {
                        v.length() / in_speed
                    } else {
                        0.0
                    };
                    first_slide = a.wear.sliding_ns;
                }
                if rising {
                    rebound = rebound.max(p.z - R);
                    rising = v.z > 0.0;
                }
                for x in [p.x, p.y, p.z, v.x, v.y, v.z, spin.omega_rad_s.y] {
                    digest = (digest ^ u64::from(x.to_bits())).wrapping_mul(1099511628211);
                }
                steps += 1;
                if steps > 3
                    && v.length() < 1e-4
                    && spin.omega_rad_s.length() < 0.002
                    && p.z <= R + 0.0001
                {
                    break;
                }
            }
            let t = turf.stats();
            assert!(t.wear_regime_steps > 0 && impact);
            println!(
                "{name},{fixture},{hz},{},{},{},{},{},{},{compact},{digest:016x},{},{},{rebound},{ratio},{first_slide},{},{}",
                grass.name(),
                env.leaf_wetness_01,
                env.root_saturation_01,
                env.standing_water_mm,
                env.sward_loss_01,
                env.roughness_01,
                p.x,
                p.y,
                t.wear_regime_steps,
                t.wear_rolling_scale_sum / t.wear_regime_steps as f64
            );
        }
    }
}

use rugid::geometry3d::Point3D as V;
use rugid::physics::{
    flexible_turf::{BallSpin, FlexibleTurf, GrassProfile, WearField, WearSample},
    surface_contact::HorizontalSurface,
};
const DT: f32 = 1. / 60.;
const R: f32 = 0.11;
const M: f32 = 0.43;
struct Grid {
    moisture: f32,
    wear: bool,
}
impl WearField for Grid {
    fn sample_at_m(&self, x: f32, y: f32) -> WearSample {
        // A smooth, synthetic scar crossing the trajectory; not a stadium survey.
        let patch = if self.wear {
            (1.0 - ((x - 2.1) / 4.0).abs()).clamp(0., 1.)
        } else {
            0.0
        };
        WearSample {
            compaction_01: patch * 0.54,
            exposure_01: (patch * (0.70 + 0.3 * y)).clamp(0., 1.),
            moisture_01: self.moisture,
        }
    }
}
fn main() {
    println!(
        "wear,moisture,initial,hash,x_m,y_m,rebound_m,roll_impulse_ns,sliding_impulse_ns,rough_steps,support_steps,rebound_steps,end_omega_y_rad_s"
    );
    for worn in [false, true] {
        for wet in [false, true] {
            for initial in ["rolling", "skidding", "drop"] {
                let field = Grid {
                    wear: worn,
                    moisture: if wet { 1.0 } else { 0.0 },
                };
                let mut turf = FlexibleTurf::new(
                    27,
                    GrassProfile::Dry,
                    HorizontalSurface::new(0., 0.56, 0.7, 0.25).unwrap(),
                );
                let mut spin = BallSpin {
                    omega_rad_s: V::new(0., if initial == "rolling" { 5. / R } else { 0. }, 0.),
                    inertia_over_mass_radius_sq: 2. / 3.,
                };
                let mut p = if initial == "drop" {
                    V::new(2.1, 0., R + 2.0)
                } else {
                    V::new(0., 0., R)
                };
                let mut v = if initial == "drop" {
                    V::zero()
                } else {
                    V::new(5., 0., 0.)
                };
                let mut first_touch = false;
                let mut rising = false;
                let mut rebound = 0.0f32;
                let mut hash = 14695981039346656037u64;
                for _ in 0..720 {
                    let from = p;
                    v.z -= 9.80665 * DT;
                    p += v * DT;
                    let a = turf
                        .resolve_sphere_with_material_and_spin(
                            from,
                            &mut p,
                            &mut v,
                            R,
                            M,
                            DT,
                            &[],
                            Some(&field),
                            Some(&mut spin),
                        )
                        .unwrap();
                    if a.support_touch && !first_touch {
                        first_touch = true;
                        rising = true;
                    }
                    if rising {
                        rebound = rebound.max(p.z - R);
                        rising = v.z > 0.;
                    }
                    for x in [p.x, p.y, p.z, v.x, v.y, v.z, spin.omega_rad_s.y] {
                        hash = (hash ^ u64::from(x.to_bits())).wrapping_mul(1099511628211);
                    }
                }
                let s = turf.stats();
                println!(
                    "{worn},{wet},{initial},{hash:016x},{},{},{},{},{},{},{},{},{}",
                    p.x,
                    p.y,
                    rebound,
                    s.wear_roll_loss_ns,
                    s.wear_sliding_ns,
                    s.wear_rough_steps,
                    s.wear_contact_steps,
                    s.wear_rebound_steps,
                    spin.omega_rad_s.y
                );
            }
        }
    }
}

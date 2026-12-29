use rugid::geometry3d::Point3D as V;
use rugid::physics::flexible_turf::{FlexibleTurf, GrassMode, GrassProfile, TurfStats};
use rugid::physics::surface_contact::HorizontalSurface;
use std::time::Instant;

const DT: f32 = 1.0 / 60.0;
const R: f32 = 0.11;
const MASS: f32 = 0.43;
fn main() {
    let args: Vec<_> = std::env::args().skip(1).collect();
    let mode = args.first().map(|x| x.as_str()).unwrap_or("dry");
    let experiment = args.get(1).map(|x| x.as_str()).unwrap_or("roll");
    let profile = match mode {
        "uniform" => None,
        "dry" => Some(GrassProfile::Dry),
        "damp" => Some(GrassProfile::Damp),
        "wet" => Some(GrassProfile::Wet),
        "soaked" => Some(GrassProfile::Soaked),
        "stitched-hybrid" => Some(GrassProfile::StitchedHybrid),
        "short" => Some(GrassProfile::Short),
        "long" => Some(GrassProfile::Long),
        _ => panic!("unknown mode"),
    };
    assert!(experiment == "roll" || experiment == "drop");
    let baseline = HorizontalSurface::new(0.0, 0.56, 0.7, 1.3).unwrap();
    let support = HorizontalSurface::new(0.0, 0.56, 0.7, 0.25).unwrap();
    let model = args.get(2).map(|x| x.as_str()).unwrap_or("palette64");
    let mode_impl = match model {
        "palette64" => GrassMode::Palette64,
        "blade-reference" => GrassMode::BladeReference,
        _ => panic!("unknown model"),
    };
    let mut turf = profile.map(|p| FlexibleTurf::with_mode(27, p, support, mode_impl));
    let drop = experiment == "drop";
    let mut p = V::new(0.0, 0.0, R + if drop { 2.0 } else { 0.0 });
    let mut v = V::new(if drop { 0.0 } else { 5.0 }, 0.0, 0.0);
    let mut hash = 0xcbf29ce484222325u64;
    let mut active_ns = Vec::new();
    let mut latencies = Vec::new();
    let mut max_v2_gain = 0.0f32;
    let mut first_rebound_m = 0.0f32;
    let mut rising = false;
    let mut first_touchdown = false;
    let trace = args.get(3).is_some_and(|x| x == "--trace");
    if trace {
        eprintln!("tick,seconds,x_m,z_m,vx_mps,vz_mps,contact_units");
    }
    let mut stopped_at = 0;
    for tick in 1..=if drop { 180 } else { 720 } {
        let from = p;
        v.z -= 9.80665 * DT;
        p += v * DT;
        let speed0 = v.dot(&v);
        let t = Instant::now();
        let (hit_floor, blade_count) = if let Some(field) = &mut turf {
            let step = field
                .resolve_sphere(from, &mut p, &mut v, R, MASS, DT)
                .unwrap();
            (step.support_touch, step.contacting_units)
        } else {
            (
                baseline
                    .resolve_sphere(from, &mut p, &mut v, R, DT)
                    .unwrap()
                    .is_some(),
                0,
            )
        };
        let ns = t.elapsed().as_nanos();
        latencies.push(ns);
        if blade_count > 0 {
            active_ns.push(ns);
        }
        if trace {
            eprintln!(
                "{tick},{},{},{},{},{},{blade_count}",
                tick as f32 * DT,
                p.x,
                p.z,
                v.x,
                v.z
            );
        }
        max_v2_gain = max_v2_gain.max(v.dot(&v) - speed0);
        if !first_touchdown && hit_floor {
            first_touchdown = true;
            rising = true;
        }
        if rising {
            first_rebound_m = first_rebound_m.max(p.z - R);
            rising = v.z > 0.0;
        }
        for f in [p.x, p.y, p.z, v.x, v.y, v.z] {
            hash = (hash ^ f.to_bits() as u64).wrapping_mul(1099511628211);
        }
        if !drop && v.x.abs() < 0.001 && stopped_at == 0 {
            stopped_at = tick;
        }
    }
    let quantile = |ns: &mut [u128], percent: usize| {
        if ns.is_empty() {
            return 0.0;
        }
        ns.sort_unstable();
        ns[(ns.len() * percent).div_ceil(100) - 1] as f64 / 1e6
    };
    let p95 = quantile(&mut latencies, 95);
    let p99 = quantile(&mut latencies, 99);
    let active_p95 = quantile(&mut active_ns, 95);
    let active_p99 = quantile(&mut active_ns, 99);
    let own_peak_rss = std::fs::read_to_string("/proc/self/status")
        .ok()
        .and_then(|s| {
            Some(
                s.lines()
                    .find(|l| l.starts_with("VmHWM:"))?
                    .split_whitespace()
                    .nth(1)?
                    .parse::<u64>()
                    .ok()?
                    * 1024,
            )
        })
        .unwrap_or(0);
    let t = turf
        .as_ref()
        .map_or(TurfStats::default(), FlexibleTurf::stats);
    assert!(
        max_v2_gain < 1e-5,
        "contact added speed-squared {max_v2_gain}"
    );
    println!(
        "{mode},{experiment},{model},{hash:016x},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}, {}, {}",
        latencies.len(),
        if turf.is_some() {
            FlexibleTurf::REPRESENTED_BLADES
        } else {
            0
        },
        t.candidates,
        t.contacts,
        t.updates,
        t.active_steps,
        t.max_contacts_per_step,
        t.peak_history,
        t.max_bend_m,
        t.normal_ns,
        t.drag_ns,
        p.x,
        first_rebound_m,
        stopped_at,
        p95,
        p99,
        active_p95,
        active_p99,
        own_peak_rss,
        t.stitch_contacts,
        t.stitch_drag_request_ns,
    );
}

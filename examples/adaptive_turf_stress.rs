use rugid::geometry3d::Point3D as V;
use rugid::physics::flexible_turf::{FlexibleTurf, FootProxy, GrassMode, GrassProfile};
use rugid::physics::surface_contact::HorizontalSurface;
use std::time::Instant;
const DT: f32 = 1.0 / 60.0;
fn main() {
    let name = std::env::args().nth(1).unwrap_or("adaptive".into());
    let mode = match name.as_str() {
        "adaptive" => GrassMode::Adaptive,
        "palette64" => GrassMode::Palette64,
        "blade-reference" => GrassMode::BladeReference,
        _ => panic!("unknown mode"),
    };
    let count = std::env::args()
        .nth(2)
        .map(|x| x.parse::<usize>().unwrap())
        .unwrap_or(1200);
    let mut ground = FlexibleTurf::with_mode(
        27,
        GrassProfile::Dry,
        HorizontalSurface::new(0.0, 0.56, 0.7, 0.25).unwrap(),
        mode,
    );
    let mut latencies = Vec::with_capacity(count);
    let mut hash = 14695981039346656037u64;
    let trace = std::env::args().nth(3).is_some_and(|x| x == "--trace");
    if trace {
        eprintln!("tick,ball_contact_units,foot_contact_units,active_patches");
    }
    for i in 0..count {
        let t = i as f32 * DT;
        // 22 staggered walking/running paths and one crossing official;
        // two actors intentionally share a path to exercise overlap merging.
        let feet: [FootProxy; 23] = std::array::from_fn(|n| {
            let k = if n == 1 { 0 } else { n };
            let lane = k as f32 * 0.18 - 2.0;
            let phase = t * 0.72 + k as f32 * 0.045;
            let x = 6.0 * phase.sin();
            let y = lane + 1.5 * phase.cos();
            let d = V::new(6.0 * phase.cos(), -1.5 * phase.sin(), 0.0).normalize();
            FootProxy {
                point_m: V::new(x, y, 0.0),
                forward_xy: d,
                load: 0.75,
            }
        });
        let feet = if mode == GrassMode::Adaptive {
            &feet[..]
        } else {
            &[][..]
        };
        let x = 5.0 * (t * 0.8).sin();
        let y = 0.3 * (t * 0.8).cos();
        let prev = V::new(x, y, 0.11);
        let mut v = V::new(4.0 * (t * 0.8).cos(), -0.24 * (t * 0.8).sin(), -0.16);
        let mut p = prev + v * DT;
        let start = Instant::now();
        let r = ground
            .resolve_sphere_with_proxies(prev, &mut p, &mut v, 0.11, 0.43, DT, feet)
            .unwrap();
        latencies.push(start.elapsed().as_nanos());
        if trace {
            let a = ground.adaptive_stats();
            eprintln!(
                "{i},{},{},{}",
                r.contacting_units, a.foot_contact_units, a.peak_exact_patches
            );
        }
        for f in [v.x, v.y, v.z, r.normal_impulse_ns, r.drag_impulse_ns] {
            hash = (hash ^ f.to_bits() as u64).wrapping_mul(1099511628211);
        }
    }
    latencies.sort_unstable();
    let q = |pct: usize| latencies[(count * pct).div_ceil(100) - 1] as f64 / 1e6;
    let a = ground.adaptive_stats();
    let b = ground.stats();
    let rss = std::fs::read_to_string("/proc/self/status")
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
    println!(
        "{name},{count},{hash:016x},{:.6},{:.6},{:.6},{:.6},{rss},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{},{}",
        q(50),
        q(95),
        q(99),
        q(100),
        b.contacts,
        a.max_proxies,
        a.foot_contact_units,
        a.overlap_merged_leaf_requests,
        a.ball_priority_patches,
        a.active_hits,
        a.compressed_hits,
        a.patches_released,
        a.max_release_error_m,
        a.dropped_updates,
        a.peak_exact_leaves,
        a.peak_exact_patches,
        a.peak_compact_patches,
        a.peak_foot_patches_per_step,
        a.peak_foot_contacts_per_step,
        b.max_contacts_per_step
    );
}

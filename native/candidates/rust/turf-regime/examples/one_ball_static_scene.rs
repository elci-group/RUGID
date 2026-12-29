// Single-threaded, deterministic narrow-phase vs real static broad-phase probe.
use rugid::geometry3d::Point3D;
use rugid::physics::collision::swept_sphere_static_sphere_time;
use std::hint::black_box;
use std::time::Instant;

const BALL: f32 = 0.11;
const OBJECT: f32 = 0.14;
const HZ: u64 = 60;

type Segment = (Point3D, Point3D);

fn objects(count: usize) -> Vec<Point3D> {
    (0..count)
        .map(|i| {
            Point3D::new(
                (i % 100) as f32 * 0.5,
                ((i / 100) % 50) as f32 * 0.5,
                (i / 5000) as f32 * 0.5,
            )
        })
        .collect()
}

// Sweep toward exactly one sphere from 0.26 m away, ending slightly inside
// the expanded target; repeat with scattered targets throughout the scene.
fn path(points: &[Point3D], index: usize) -> Segment {
    let p = points[(index * 189_013 + 19) % points.len()];
    (
        Point3D::new(p.x - 0.26, p.y + 0.10, p.z),
        Point3D::new(p.x - 0.02, p.y - 0.01, p.z),
    )
}

#[derive(Clone, Copy, Default)]
struct Counts {
    x_slice: u64,
    narrow: u64,
    hit: u64,
    hit_time_signature: u64,
}

fn query(points: &[Point3D], (a, b): Segment, use_index: bool, counts: &mut Counts) {
    // Spheres all have the same radius. Expand the swept AABB accordingly.
    let r = BALL + OBJECT + 0.000_01; // conservative f32 boundary margin
    let (x0, x1) = (a.x.min(b.x) - r, a.x.max(b.x) + r);
    let (y0, y1) = (a.y.min(b.y) - r, a.y.max(b.y) + r);
    let (z0, z1) = (a.z.min(b.z) - r, a.z.max(b.z) + r);
    let scan = if use_index {
        let begin = points.partition_point(|p| p.x < x0);
        let end = points.partition_point(|p| p.x <= x1);
        counts.x_slice += (end - begin) as u64;
        &points[begin..end]
    } else {
        points
    };
    for &p in scan {
        if use_index && (p.y < y0 || p.y > y1 || p.z < z0 || p.z > z1) {
            continue;
        }
        counts.narrow += 1;
        if let Some(hit) = swept_sphere_static_sphere_time(a, b, BALL, p, OBJECT) {
            counts.hit += 1;
            for word in [p.x.to_bits(), p.y.to_bits(), p.z.to_bits(), hit.to_bits()] {
                counts.hit_time_signature =
                    (counts.hit_time_signature ^ u64::from(word)).wrapping_mul(1099511628211);
            }
        }
    }
}

fn main() {
    let mut args = std::env::args().skip(1);
    let count: usize = args.next().expect("object count").parse().unwrap();
    let mode = args.next().expect("scan|indexed");
    assert!((1..=1_000_000).contains(&count) && (mode == "scan" || mode == "indexed"));
    let ticks: usize = args.next().map(|x| x.parse().unwrap()).unwrap_or(600);
    assert!((1..=100_000).contains(&ticks));
    let points = objects(count);
    let paths: Vec<_> = (0..ticks).map(|i| path(&points, i)).collect();
    let indexed = mode == "indexed";
    // Exclude static scene construction from query timings, include it in process RSS.
    let t0 = Instant::now();
    let mut points = points;
    if indexed {
        points.sort_unstable_by(|a, b| a.x.total_cmp(&b.x));
    }
    let build_index = t0.elapsed();
    let warmup = ticks.min(60);
    let mut discard = Counts::default();
    for p in &paths[..warmup] {
        query(&points, black_box(*p), indexed, &mut discard);
    }
    black_box(discard);

    let mut latencies = Vec::with_capacity(ticks);
    let mut counts = Counts::default();
    let t0 = Instant::now();
    for p in paths {
        let t1 = Instant::now();
        let hits_before = counts.hit;
        query(black_box(&points), black_box(p), indexed, &mut counts);
        latencies.push(t1.elapsed().as_nanos());
        assert_eq!(counts.hit - hits_before, 1, "expected one target per query");
    }
    let elapsed = t0.elapsed().as_secs_f64();
    black_box(counts);
    latencies.sort_unstable();
    let q = |pct: usize| latencies[(ticks * pct).div_ceil(100) - 1];
    assert_eq!(
        counts.hit, ticks as u64,
        "fixture expected exactly one hit per query"
    );
    let own_peak_rss_bytes = std::fs::read_to_string("/proc/self/status")
        .ok()
        .and_then(|status| {
            status
                .lines()
                .find(|line| line.starts_with("VmHWM:"))?
                .split_whitespace()
                .nth(1)?
                .parse::<u64>()
                .ok()
        })
        .map(|kib| (kib * 1024).to_string())
        .unwrap_or_else(|| "null".into());
    println!(
        concat!(
            "{{\"mode\":\"{}\",\"objects\":{},\"ticks\":{},\"nominal_hz\":{},",
            "\"scene_pair_opportunities\":{},\"x_slice_checks\":{},\"narrow_checks\":{},",
            "\"hits\":{},\"hit_time_signature\":\"{:016x}\",\"query_wall_seconds\":{},\"index_build_ms\":{},",
            "\"p50_query_ms\":{},\"p95_query_ms\":{},\"p99_query_ms\":{},\"max_query_ms\":{},",
            "\"queries_per_wall_second\":{},\"narrow_checks_per_wall_second\":{},\"own_peak_rss_bytes\":{}}}"
        ),
        mode,
        count,
        ticks,
        HZ,
        count * ticks,
        counts.x_slice,
        counts.narrow,
        counts.hit,
        counts.hit_time_signature,
        elapsed,
        build_index.as_secs_f64() * 1000.0,
        q(50) as f64 / 1e6,
        q(95) as f64 / 1e6,
        q(99) as f64 / 1e6,
        q(100) as f64 / 1e6,
        ticks as f64 / elapsed,
        counts.narrow as f64 / elapsed,
        own_peak_rss_bytes,
    );
}

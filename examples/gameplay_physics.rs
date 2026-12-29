//! Run: cargo run --release --locked --no-default-features --example gameplay_physics
//! Headless Linux throughput probe; not a total title-frame or console claim.

use rugid::cell::CellId;
use rugid::geometry3d::Point3D;
use rugid::physics::{collision::Collider, core::PhysicsState, system::PhysicsSystem};
use sha2::{Digest, Sha256};
use std::time::Instant;

const ACTORS: usize = 128;
const DECOYS: usize = 1024;
const STATIC_BOXES: usize = 2 * ACTORS + DECOYS;
const WARM_TICKS: usize = 120;
const DEFAULT_TICKS: usize = 720;
const MAX_TICKS: usize = 72_000;
const DT: f32 = 1. / 120.;
const RADIUS: f32 = 0.25;

fn p(x: f32, y: f32, z: f32) -> Point3D {
    Point3D::new(x, y, z)
}

fn world(reversed: bool) -> PhysicsSystem {
    let mut system = PhysicsSystem::new();
    system.gravity = p(0., -9.81, 0.);
    let mut bodies = Vec::new();
    let mut statics = vec![(
        CellId(1000),
        Collider::Plane {
            point: p(0., 0., 0.),
            normal: p(0., 1., 0.),
        },
    )];
    for i in 0..ACTORS {
        let x = (i % 16) as f32 * 6.;
        let z = (i / 16) as f32 * 6.;
        let mut state = PhysicsState::new(1.);
        state.position = p(x, 0.5 + (i % 7) as f32 * 0.125, z);
        let direction = if i % 2 == 0 { 1. } else { -1. };
        state.velocity = p(direction * (6. + (i % 5) as f32 * 0.5), 0., 0.);
        state.material.restitution = 0.35;
        state.material.friction = 0.0;
        bodies.push((CellId(i as u64 + 1), state));
        for (side, at) in [-1.75, 1.50].into_iter().enumerate() {
            statics.push((
                CellId(1001 + (2 * i + side) as u64),
                Collider::Aabb {
                    min: p(x + at, 0., z - 1.),
                    max: p(x + at + 0.25, 2., z + 1.),
                },
            ));
        }
    }
    for i in 0..DECOYS {
        let x = (i % 32) as f32 * 3. - 120.;
        let z = (i / 32) as f32 * 3. + 100.;
        statics.push((
            CellId(5000 + i as u64),
            Collider::Aabb {
                min: p(x, 0., z),
                max: p(x + 1., 3.0, z + 1.),
            },
        ));
    }
    if reversed {
        bodies.reverse();
        statics.reverse();
    }
    for (id, state) in bodies {
        system.register(id, state);
        assert!(system.set_sphere(id, RADIUS));
    }
    for (id, collider) in statics {
        system.register_static_collider(id, collider);
    }
    system
}

struct Run {
    samples: Vec<u128>,
    prepare: u128,
    contacts: u64,
    narrow_tests: u64,
    limited_bodies: u64,
    invalid_bodies: u64,
    digest: String,
}

fn run(reversed: bool, ticks: usize) -> Run {
    let mut system = world(reversed);
    let t0 = Instant::now();
    system.prepare_static_world();
    let prepare = t0.elapsed().as_nanos();
    let mut samples = Vec::with_capacity(ticks);
    let (mut contacts, mut narrow_tests, mut limited_bodies, mut invalid_bodies) = (0, 0, 0, 0);
    let mut digest = Sha256::new();
    for _ in 0..ticks {
        let t0 = Instant::now();
        let report = system.step(DT);
        samples.push(t0.elapsed().as_nanos());
        assert!(report.accepted);
        for metric in [
            report.contacts,
            report.narrow_tests,
            report.limited_bodies,
            report.invalid_bodies,
        ] {
            digest.update((metric as u64).to_le_bytes());
        }
        contacts += report.contacts as u64;
        narrow_tests += report.narrow_tests as u64;
        limited_bodies += report.limited_bodies as u64;
        invalid_bodies += report.invalid_bodies as u64;
        // Hashing and sanity checks are outside the measured step.
        for i in 0..ACTORS {
            let id = CellId(i as u64 + 1);
            let state = &system.states[&id];
            for v in [state.position, state.velocity, state.acceleration] {
                for word in [v.x, v.y, v.z] {
                    assert!(word.is_finite(), "invalid numeric state for actor {id:?}");
                    digest.update(word.to_bits().to_le_bytes());
                }
            }
            let x = (i % 16) as f32 * 6.;
            assert!((x - 1.251..=x + 1.251).contains(&state.position.x));
            assert!(state.position.y >= RADIUS - 0.00002);
        }
    }
    samples.sort_unstable();
    Run {
        samples,
        prepare,
        contacts,
        narrow_tests,
        limited_bodies,
        invalid_bodies,
        digest: format!("{:x}", digest.finalize()),
    }
}

fn percentile_ms(samples: &[u128], percentile: usize) -> f64 {
    samples[(samples.len() * percentile).div_ceil(100) - 1] as f64 / 1e6
}

fn main() {
    let args: Vec<_> = std::env::args().skip(1).collect();
    let ticks = match args.as_slice() {
        [] => DEFAULT_TICKS,
        [flag, count] if flag == "--ticks" => count
            .parse::<usize>()
            .ok()
            .filter(|n| (1..=MAX_TICKS).contains(n))
            .unwrap_or_else(|| usage()),
        _ => usage(),
    };
    let mut warm = world(false);
    warm.prepare_static_world();
    for _ in 0..WARM_TICKS {
        assert!(warm.step(DT).accepted);
    }
    drop(warm);
    let a = run(false, ticks);
    let b = run(true, ticks);
    if ticks >= DEFAULT_TICKS {
        assert_ne!(a.contacts, 0);
    }
    assert_ne!(a.narrow_tests, 0);
    assert_eq!(a.digest, b.digest, "reordered registrations changed replay");
    assert_eq!(
        a.limited_bodies + a.invalid_bodies + b.limited_bodies + b.invalid_bodies,
        0
    );
    println!("{{");
    println!(r#"  "actors": {ACTORS}, "static_boxes": {STATIC_BOXES}, "static_planes": 1,"#);
    println!(
        r#"  "warmup_ticks_other_world": {WARM_TICKS}, "measured_ticks_per_run": {ticks}, "hz": 120,"#
    );
    println!(
        r#"  "scenario": "128 isolated 6m-grid lanes, ground plane, two finite walls per lane, 1024 remote boxes; radii 0.25m; no actor-actor contacts","#
    );
    println!(r#"  "replay_sha256": "{}", "runs": ["#, a.digest);
    for (i, result) in [a, b].iter().enumerate() {
        let ms = |p| percentile_ms(&result.samples, p);
        println!(
            r#"    {{"reverse_registration": {}, "bvh_prepare_ms": {:.6}, "steady_step_p50_ms": {:.6}, "steady_step_p95_ms": {:.6}, "steady_step_p99_ms": {:.6}, "steady_step_max_ms": {:.6}, "contacts": {}, "narrow_tests": {}, "limited_bodies": {}, "invalid_bodies": {}}}{}"#,
            i == 1,
            result.prepare as f64 / 1e6,
            ms(50),
            ms(95),
            ms(99),
            ms(100),
            result.contacts,
            result.narrow_tests,
            result.limited_bodies,
            result.invalid_bodies,
            if i == 0 { "," } else { "" }
        );
    }
    println!("  ]\n}}");
}

fn usage() -> ! {
    eprintln!("usage: gameplay_physics [--ticks 1..={MAX_TICKS}]");
    std::process::exit(2)
}

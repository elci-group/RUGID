//! Comparative deterministic stress of the opt-in contact module, not a game-frame benchmark.
use rugid::{cell::CellId, geometry3d::Point3D, physics::gameplay::*};
use std::time::Instant;
const LANES: u64 = 64;
const STEPS: usize = 14_400;

fn p(x: f32, y: f32, z: f32) -> Point3D {
    Point3D::new(x, y, z)
}
fn build(reverse: bool) -> GameplayWorld {
    let mut world = GameplayWorld::default();
    // Horizontal lanes isolate repeatability. Plane and gravity are qualified
    // by the mixed-contact regression rather than multiplying resting work here.
    let mut entries = Vec::new();
    for lane in 0..LANES {
        let x = lane as f32 * 10.;
        for (i, offset, vx, mass) in [
            (0, -2., 0., 0.),
            (1, -0.8, 4., 1.),
            (2, 0.8, -4., 1.),
            (3, 2., 0., 0.),
        ] {
            entries.push((
                CellId(4 * lane + i + 1),
                SphereDesc {
                    position: p(x + offset, 0., 0.),
                    velocity: p(vx, 0., 0.),
                    radius: 0.2,
                    mass,
                    restitution: 1.,
                    friction: 0.,
                },
            ));
        }
    }
    if reverse {
        entries.reverse();
    }
    for (id, b) in entries {
        world.insert(id, b).unwrap();
    }
    world
}
fn hash(h: &mut u64, n: u64) {
    *h = (*h ^ n).wrapping_mul(0x100000001b3);
}
fn run(reverse: bool, ticks: usize) -> (u64, usize, Vec<u128>) {
    let mut w = build(reverse);
    let mut times = Vec::with_capacity(ticks);
    let mut digest = 0xcbf29ce484222325;
    let mut hits = 0;
    for _ in 0..ticks {
        let t = Instant::now();
        let report = w.step(1. / 120.).unwrap();
        times.push(t.elapsed().as_nanos());
        hits += report.contacts.len();
        for c in report.contacts {
            hash(&mut digest, c.body.0);
            hash(
                &mut digest,
                match c.other {
                    ContactKind::Pair(id) => id.0,
                    _ => unreachable!(),
                },
            );
            hash(&mut digest, c.seconds.to_bits());
        }
        for lane in 0..LANES {
            let a = w.state(CellId(4 * lane + 2)).unwrap();
            let b = w.state(CellId(4 * lane + 3)).unwrap();
            let origin = lane as f32 * 10.;
            assert!(a.0.x >= origin - 1.6001 && b.0.x <= origin + 1.6001);
            assert!(b.0.x - a.0.x >= 0.3999);
            for v in [a.0.x, a.1.x, b.0.x, b.1.x] {
                hash(&mut digest, u64::from(v.to_bits()));
            }
        }
    }
    times.sort_unstable();
    (digest, hits, times)
}
fn main() {
    run(false, 240);
    let a = run(false, STEPS);
    let b = run(true, STEPS);
    assert_eq!((a.0, a.1), (b.0, b.1));
    assert!(a.1 > 1000);
    let ms =
        |r: &(u64, usize, Vec<u128>), p: usize| r.2[(STEPS * p).div_ceil(100) - 1] as f64 / 1e6;
    println!(
        "{{\"moving\":128,\"anchors\":128,\"ticks_each\":{STEPS},\"hz\":120,\"contacts_each\":{},\"replay\":\"{:016x}\",\"p99_ms\":[{},{}],\"max_ms\":[{},{}]}}",
        a.1,
        a.0,
        ms(&a, 99),
        ms(&b, 99),
        ms(&a, 100),
        ms(&b, 100)
    );
}

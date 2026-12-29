use rugid::cell::CellId;
use rugid::geometry3d::Point3D;
use rugid::physics::{collision::Collider, core::PhysicsState, system::PhysicsSystem};

fn p(x: f32, y: f32, z: f32) -> Point3D {
    Point3D::new(x, y, z)
}

fn empty() -> PhysicsSystem {
    let mut world = PhysicsSystem::new();
    world.gravity = p(0., 0., 0.);
    world
}

fn actor(
    world: &mut PhysicsSystem,
    n: u64,
    position: Point3D,
    velocity: Point3D,
    radius: f32,
    restitution: f32,
    friction: f32,
) -> CellId {
    let id = CellId(n);
    let mut state = PhysicsState::new(1.);
    state.position = position;
    state.velocity = velocity;
    state.material.restitution = restitution;
    state.material.friction = friction;
    world.register(id, state);
    assert!(world.set_sphere(id, radius));
    id
}

fn wall(world: &mut PhysicsSystem, n: u64, min: Point3D, max: Point3D) {
    world.register_static_collider(CellId(n), Collider::Aabb { min, max });
}

fn floor(world: &mut PhysicsSystem, id: u64) {
    world.register_static_collider(
        CellId(id),
        Collider::Plane {
            point: p(0., 0., 0.),
            normal: p(0., 1., 0.),
        },
    );
}

#[test]
fn fast_sphere_stops_at_thin_wall_without_tunnelling() {
    let mut world = empty();
    wall(&mut world, 90, p(0., -2., -2.), p(0.005, 2., 2.));
    let id = actor(&mut world, 1, p(-3., 0., 0.), p(400., 0., 0.), 0.2, 0., 0.);
    let report = world.step(1. / 60.);
    assert!(report.accepted && report.contacts >= 1);
    assert_eq!(report.invalid_bodies + report.limited_bodies, 0);
    let state = &world.states[&id];
    assert!((-0.201..=-0.19999).contains(&state.position.x), "{state:?}");
    assert!(state.velocity.x.abs() <= 1e-3, "{state:?}");
}

#[test]
fn restitution_changes_response_and_preserves_remaining_step_time() {
    let mut world = empty();
    wall(&mut world, 90, p(0., -2., -2.), p(0.005, 2., 2.));
    let id = actor(&mut world, 1, p(-0.5, 0., 0.), p(60., 0., 0.), 0.1, 0.5, 0.);
    let result = world.step(1. / 60.);
    assert!(result.accepted && result.contacts >= 1);
    let state = &world.states[&id];
    assert!((state.velocity.x + 30.).abs() < 1e-3, "{state:?}");
    assert!((state.position.x + 0.4).abs() < 1e-3, "{state:?}");
}

#[test]
fn repeated_floor_contacts_settle_and_friction_slows_lateral_motion() {
    let mut world = empty();
    world.gravity = p(0., -9.81, 0.);
    floor(&mut world, 90);
    let rough = actor(&mut world, 1, p(0., 1.5, 2.), p(4., 0., 0.), 0.3, 0., 1.);
    let smooth = actor(&mut world, 2, p(0., 1.5, -2.), p(4., 0., 0.), 0.3, 0., 0.);
    let mut contacts = 0;
    for _ in 0..240 {
        let report = world.step(1. / 120.);
        assert!(report.accepted);
        assert_eq!(report.invalid_bodies + report.limited_bodies, 0);
        contacts += report.contacts;
        for id in [rough, smooth] {
            assert!(world.states[&id].position.y >= 0.29998);
        }
    }
    assert!(contacts > 10);
    let (rough, smooth) = (&world.states[&rough], &world.states[&smooth]);
    for state in [rough, smooth] {
        assert!((state.position.y - 0.3).abs() < 0.001, "{state:?}");
        assert!(state.velocity.y.abs() < 0.01, "{state:?}");
    }
    assert!(rough.velocity.x < 1.0, "{rough:?}");
    assert!((smooth.velocity.x - 4.).abs() < 0.01, "{smooth:?}");
}

fn corner(reversed: bool) -> (PhysicsSystem, [CellId; 2]) {
    let mut world = empty();
    let obstacles = [
        (90, p(0., -2., -4.), p(0.02, 2., 4.)),
        (100, p(-4., -2., 0.), p(4., 2., 0.02)),
    ];
    let ordered = if reversed { [1, 0] } else { [0, 1] };
    for i in ordered {
        let (n, lo, hi) = obstacles[i];
        wall(&mut world, n, lo, hi);
    }
    let ids = [CellId(1), CellId(2)];
    for i in ordered {
        actor(
            &mut world,
            ids[i].0,
            p(-0.5, 0.5 * i as f32, -0.5),
            p(60., 0., 60.),
            0.15,
            0.,
            0.,
        );
    }
    (world, ids)
}

#[test]
fn simultaneous_corner_contacts_constrain_both_axes_and_replay_identically() {
    let (mut original, ids) = corner(false);
    let (mut reordered, _) = corner(true);
    for i in 0..20 {
        let a = original.step(1. / 60.);
        let b = reordered.step(1. / 60.);
        assert!(a.accepted && b.accepted);
        assert_eq!(
            (
                a.contacts,
                a.narrow_tests,
                a.limited_bodies,
                a.invalid_bodies
            ),
            (
                b.contacts,
                b.narrow_tests,
                b.limited_bodies,
                b.invalid_bodies
            )
        );
        assert_eq!(a.invalid_bodies + a.limited_bodies, 0);
        if i == 0 {
            assert!(a.contacts >= 4);
        }
        for id in ids {
            let s = &original.states[&id];
            let t = &reordered.states[&id];
            for (u, v) in [(s.position, t.position), (s.velocity, t.velocity)] {
                assert_eq!(
                    [u.x.to_bits(), u.y.to_bits(), u.z.to_bits()],
                    [v.x.to_bits(), v.y.to_bits(), v.z.to_bits()]
                );
            }
            assert!(
                (-0.151..=-0.14999).contains(&s.position.x)
                    && (-0.151..=-0.14999).contains(&s.position.z),
                "{s:?}"
            );
            assert!(
                s.velocity.x.abs() < 1e-3 && s.velocity.z.abs() < 1e-3,
                "{s:?}"
            );
        }
    }
}

#[test]
fn distant_boxes_do_not_multiply_nearby_narrow_phase_calls() {
    let mut near = empty();
    let mut crowded = empty();
    for world in [&mut near, &mut crowded] {
        wall(world, 90, p(0., -2., -2.), p(0.005, 2., 2.));
        actor(world, 1, p(-0.5, 0., 0.), p(60., 0., 0.), 0.1, 0., 0.);
    }
    for i in 0..2048 {
        let x = i as f32 * 2. + 20.;
        wall(&mut crowded, 1000 + i, p(x, -2., -2.), p(x + 1., 2., 2.));
    }
    let small = near.step(1. / 60.);
    let large = crowded.step(1. / 60.);
    assert!(small.accepted && large.accepted);
    assert!(small.narrow_tests > 0 && small.narrow_tests < 16);
    assert_eq!(small.narrow_tests, large.narrow_tests);
    assert_eq!(near.states, crowded.states);
}

#[test]
fn impact_budget_freezes_unresolved_remainder_inside_corridor() {
    let mut world = empty();
    wall(&mut world, 90, p(-0.02, -2., -2.), p(0., 2., 2.));
    wall(&mut world, 91, p(1., -2., -2.), p(1.02, 2., 2.));
    let id = actor(&mut world, 1, p(0.5, 0., 0.), p(1000., 0., 0.), 0.1, 1., 0.);
    let report = world.step(1. / 60.);
    assert!(report.accepted && report.contacts > 1);
    assert_eq!(report.limited_bodies, 1);
    assert_eq!(report.invalid_bodies, 0);
    let state = &world.states[&id];
    assert!((0.09999..=0.90001).contains(&state.position.x), "{state:?}");
    assert_eq!(state.velocity, Point3D::zero());
}

#[test]
fn invalid_timestep_does_not_consume_accumulated_force() {
    let mut world = empty();
    let id = actor(&mut world, 1, p(-1., 0., 0.), p(1., 0., 0.), 0.1, 0., 0.);
    world
        .states
        .get_mut(&id)
        .unwrap()
        .apply_force(p(1., 0., 0.));
    let before = world.states.clone();
    for dt in [f32::NAN, -0.01, f32::INFINITY] {
        assert!(!world.step(dt).accepted);
        assert_eq!(before, world.states);
    }
    assert!(world.step(1. / 60.).accepted);
    assert_eq!(world.states[&id].acceleration, p(0., 0., 0.));
}

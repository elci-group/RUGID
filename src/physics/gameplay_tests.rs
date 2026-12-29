use crate::{cell::CellId, geometry3d::Point3D, physics::gameplay::*};

fn p(x: f32, y: f32, z: f32) -> Point3D {
    Point3D::new(x, y, z)
}
fn sphere(x: f32, y: f32, vx: f32, m: f32) -> SphereDesc {
    SphereDesc {
        position: p(x, y, 0.),
        velocity: p(vx, 0., 0.),
        radius: 0.25,
        mass: m,
        restitution: 1.,
        friction: 0.0,
    }
}
fn close(want: f32, actual: f32) {
    assert!((want - actual).abs() < 2e-5, "{want} != {actual}");
}

#[test]
fn two_fast_moving_bodies_cannot_cross_between_ticks() {
    let mut w = GameplayWorld::default();
    w.insert(CellId(1), sphere(-1., 0., 100., 1.)).unwrap();
    w.insert(CellId(2), sphere(1., 0., -100., 1.)).unwrap();
    let r = w.step(0.015).unwrap();
    assert_eq!(r.contacts.len(), 1);
    assert!((r.contacts[0].seconds - 0.0075).abs() < 1e-9);
    assert_eq!(r.contacts[0].other, ContactKind::Pair(CellId(2)));
    close(-1., w.state(CellId(1)).unwrap().0.x);
    close(1., w.state(CellId(2)).unwrap().0.x);
    close(-100., w.state(CellId(1)).unwrap().1.x);
    close(100., w.state(CellId(2)).unwrap().1.x);
}

#[test]
fn off_axis_near_miss_and_tangency_are_not_collisions() {
    for offset in [0.5, 0.50001, 1.] {
        let mut w = GameplayWorld::default();
        w.insert(CellId(1), sphere(-1., 0., 250., 1.)).unwrap();
        w.insert(CellId(2), sphere(1., offset, -250., 1.)).unwrap();
        let r = w.step(0.015).unwrap();
        assert!(r.contacts.is_empty(), "{offset}");
        close(250., w.state(CellId(1)).unwrap().1.x);
    }
}

#[test]
fn unequal_mass_obeys_linear_momentum_and_impulse() {
    let mut w = GameplayWorld::default();
    w.insert(CellId(1), sphere(-0.6, 0., 10., 1.)).unwrap();
    w.insert(CellId(2), sphere(0., 0., 0., 3.)).unwrap();
    let r = w.step(0.05).unwrap();
    assert_eq!(r.contacts.len(), 1);
    close(15., r.contacts[0].normal_impulse_ns as f32);
    let (a, b) = (
        w.state(CellId(1)).unwrap().1.x,
        w.state(CellId(2)).unwrap().1.x,
    );
    close(-5., a);
    close(5., b);
    close(10., a + 3. * b);
    close(50., 0.5 * a * a + 1.5 * b * b);
}

#[test]
fn floor_and_anchored_obstacle_share_the_moving_contact_timeline() {
    let mut w = GameplayWorld::default();
    w.set_gravity(p(0., -9.81, 0.)).unwrap();
    w.add_plane(CellId(100), p(0., 0., 0.), p(0., 1., 0.), 0., 0.)
        .unwrap();
    w.insert(CellId(1), sphere(0., 0.25, 20., 1.)).unwrap();
    w.insert(CellId(2), sphere(1., 0.25, 0., 1.)).unwrap();
    w.insert(CellId(3), sphere(2., 0.25, 0., 0.)).unwrap();
    let dt = 0.055;
    let r = w.step(dt).unwrap();
    let pairs: Vec<_> = r
        .contacts
        .iter()
        .filter(|e| matches!(e.other, ContactKind::Pair(_)))
        .collect();
    assert_eq!(pairs.len(), 2);
    assert_eq!(pairs[0].other, ContactKind::Pair(CellId(2)));
    assert_eq!(pairs[1].other, ContactKind::Pair(CellId(3)));
    assert!(
        r.contacts
            .iter()
            .any(|e| e.other == ContactKind::Plane(CellId(100)))
    );
    assert!(
        r.contacts
            .windows(2)
            .all(|pair| pair[0].seconds <= pair[1].seconds)
    );
    close(-20., w.state(CellId(2)).unwrap().1.x);
    assert_eq!(w.state(CellId(3)), Some((p(2., 0.25, 0.), p(0., 0., 0.))));
}

#[test]
fn stationary_overlap_separates_and_replay_ignores_registration_order() {
    fn run(order: [u64; 3]) -> (Vec<Contact>, Vec<(Point3D, Point3D)>) {
        let mut w = GameplayWorld::default();
        for i in order {
            w.insert(CellId(i), sphere(if i == 3 { 3. } else { 0. }, 0., 0., 1.))
                .unwrap();
        }
        let r = w.step(1. / 120.).unwrap();
        let state = (1..=3)
            .map(|i| w.state(CellId(i)).unwrap())
            .collect::<Vec<_>>();
        assert!(state[0].0.x - state[1].0.x >= 0.5);
        (r.contacts, state)
    }
    assert_eq!(run([1, 2, 3]), run([3, 2, 1]));
}

#[test]
fn impossible_geometry_and_dense_overload_roll_back_without_consuming_motion() {
    let mut w = GameplayWorld::default();
    w.set_gravity(p(0., -9.81, 0.)).unwrap();
    w.add_plane(CellId(10), p(0., 0., 0.), p(1., 0., 0.), 0., 0.)
        .unwrap();
    w.add_plane(CellId(11), p(0.1, 0., 0.), p(-1., 0., 0.), 0., 0.)
        .unwrap();
    let id = CellId(1);
    w.insert(id, sphere(0.05, 0., 5., 1.)).unwrap();
    let before = w.state(id);
    assert_eq!(w.step(1. / 120.), Err(StepError::ContactBudget));
    assert_eq!(w.state(id), before);

    let mut crowded = GameplayWorld::default();
    for i in 0..450 {
        crowded.insert(CellId(i), sphere(0., 0., 0., 1.)).unwrap();
    }
    assert_eq!(crowded.step(1. / 120.), Err(StepError::ContactBudget));
    assert_eq!(
        crowded.state(CellId(449)),
        Some((p(0., 0., 0.), p(0., 0., 0.)))
    );
    assert_eq!(crowded.step(f64::NAN), Err(StepError::InvalidInput));
}

#[test]
fn spread_along_z_does_not_exhaust_the_candidate_budget() {
    let mut w = GameplayWorld::default();
    for i in 0..450 {
        let mut b = sphere(0., 0., 0., 1.);
        b.position.z = 2. * i as f32;
        w.insert(CellId(i), b).unwrap();
    }
    let report = w.step(1. / 120.).unwrap();
    assert!(report.contacts.is_empty());
    assert_eq!(report.scanned_pairs, 0);
}

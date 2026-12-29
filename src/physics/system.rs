use crate::cell::CellId;
use crate::geometry3d::Point3D;
use crate::physics::collision::{Collider, CollisionEvent, check_continuous_collision};
use crate::physics::core::PhysicsState;
use std::collections::{BTreeMap, HashMap};

const MAX_STEP: f32 = 0.1;
const MAX_IMPACTS: usize = 8;
const MIN_BOUNCE_SPEED: f32 = 0.5;
const WORLD_LIMIT: f32 = 100_000.0;

#[derive(Debug, Default, Clone, Copy, PartialEq, Eq)]
pub struct StepReport {
    pub accepted: bool,
    pub contacts: usize,
    pub narrow_tests: usize,
    pub limited_bodies: usize,
    pub invalid_bodies: usize,
}

#[derive(Debug, Clone, PartialEq)]
pub struct ContactTrace {
    pub body: CellId,
    pub collider: CellId,
    /// Seconds since the beginning of this step.
    pub time: f32,
    pub point: Point3D,
    pub normal: Point3D,
    pub incoming_normal_speed: f32,
}

#[derive(Clone, Copy)]
struct Bounds {
    min: [f32; 3],
    max: [f32; 3],
}
impl Bounds {
    fn union(self, other: Self) -> Self {
        Self {
            min: std::array::from_fn(|i| self.min[i].min(other.min[i])),
            max: std::array::from_fn(|i| self.max[i].max(other.max[i])),
        }
    }

    fn swept(start: Point3D, end: Point3D, radius: f32) -> Self {
        let (a, b) = (xyz(start), xyz(end));
        Self {
            min: std::array::from_fn(|i| a[i].min(b[i]) - radius),
            max: std::array::from_fn(|i| a[i].max(b[i]) + radius),
        }
    }

    fn intersects(self, other: Self) -> bool {
        (0..3).all(|i| self.min[i] <= other.max[i] && self.max[i] >= other.min[i])
    }
}

enum Bvh {
    Leaf(Bounds, u64),
    Branch(Bounds, Box<Bvh>, Box<Bvh>),
}

impl Bvh {
    fn build(items: &mut [(u64, Bounds)]) -> Option<Self> {
        let all = items.iter().map(|(_, b)| *b).reduce(Bounds::union)?;
        if items.len() == 1 {
            return Some(Self::Leaf(all, items[0].0));
        }

        let axis = (0..3)
            .max_by(|&a, &b| (all.max[a] - all.min[a]).total_cmp(&(all.max[b] - all.min[b])))
            .unwrap();
        let middle = items.len() / 2;
        items.select_nth_unstable_by(middle, |(id_a, a), (id_b, b)| {
            (a.min[axis] + a.max[axis])
                .total_cmp(&(b.min[axis] + b.max[axis]))
                .then_with(|| id_a.cmp(id_b))
        });
        let (left, right) = items.split_at_mut(middle);
        Some(Self::Branch(
            all,
            Box::new(Self::build(left).unwrap()),
            Box::new(Self::build(right).unwrap()),
        ))
    }

    fn visit(&self, query: Bounds, visitor: &mut impl FnMut(u64)) {
        match self {
            Self::Leaf(bounds, id) if bounds.intersects(query) => visitor(*id),
            Self::Branch(bounds, left, right) if bounds.intersects(query) => {
                left.visit(query, visitor);
                right.visit(query, visitor);
            }
            _ => {}
        }
    }
}

#[derive(Default)]
struct StaticWorld {
    colliders: BTreeMap<u64, Collider>,
    planes: Vec<u64>,
    boxes: Option<Bvh>,
    dirty: bool,
}

impl StaticWorld {
    fn rebuild(&mut self) {
        if !self.dirty {
            return;
        }
        let mut items = Vec::new();
        self.planes.clear();
        for (&id, collider) in &self.colliders {
            match collider {
                Collider::Plane { .. } => self.planes.push(id),
                Collider::Aabb { min, max } => items.push((
                    id,
                    Bounds {
                        min: xyz(*min),
                        max: xyz(*max),
                    },
                )),
                Collider::Sphere { .. } => unreachable!("only planes and boxes can register"),
            }
        }
        self.boxes = Bvh::build(&mut items);
        self.dirty = false;
    }

    fn first(
        &self,
        start: Point3D,
        end: Point3D,
        radius: f32,
        solve: bool,
        narrow_tests: &mut usize,
    ) -> Option<(CellId, CollisionEvent)> {
        let mut best: Option<(CellId, CollisionEvent)> = None;
        let skin = contact_skin(start);
        let mut examine = |id| {
            let collider = &self.colliders[&id];
            *narrow_tests += 1;
            let maybe_hit = if solve {
                let approaching = |hit: &CollisionEvent| (end - start).dot(&hit.normal) < 0.0;
                // Boxes report initial overlap in the moving query. A
                // separating plane sweep deliberately omits overlap, so
                // test the initial position independently for planes.
                let legitimate = |hit: &CollisionEvent| {
                    hit.t > 0.0
                        || approaching(hit)
                        || radius - (start - hit.point).dot(&hit.normal) > skin * 0.25
                };
                check_continuous_collision(start, end, radius, collider)
                    .filter(legitimate)
                    .or_else(|| match collider {
                        Collider::Plane { .. } => {
                            check_continuous_collision(start, start, radius, collider)
                                .filter(legitimate)
                        }
                        _ => None,
                    })
            } else {
                check_continuous_collision(start, end, radius, collider)
            };
            if let Some(hit) = maybe_hit
                && best.as_ref().is_none_or(|(old_id, old)| {
                    hit.t.total_cmp(&old.t).then(id.cmp(&old_id.0)).is_lt()
                })
            {
                best = Some((CellId(id), hit));
            }
        };
        if self.dirty {
            self.colliders.keys().copied().for_each(examine);
        } else {
            self.planes.iter().copied().for_each(&mut examine);
            if let Some(boxes) = &self.boxes {
                boxes.visit(Bounds::swept(start, end, radius + skin), &mut examine);
            }
        }
        best
    }
}

pub struct PhysicsSystem {
    pub gravity: Point3D,
    pub states: HashMap<CellId, PhysicsState>,
    world: StaticWorld,
    spheres: BTreeMap<u64, f32>,
}

fn xyz(p: Point3D) -> [f32; 3] {
    [p.x, p.y, p.z]
}

fn finite(p: Point3D) -> bool {
    xyz(p).into_iter().all(f32::is_finite)
}

fn in_world(p: Point3D) -> bool {
    xyz(p).into_iter().all(|v| v.abs() <= WORLD_LIMIT)
}

fn contact_skin(p: Point3D) -> f32 {
    (xyz(p).into_iter().map(f32::abs).fold(0.0, f32::max) * (4.0 * f32::EPSILON)).max(0.0001)
}

impl Default for PhysicsSystem {
    fn default() -> Self {
        Self::new()
    }
}

impl PhysicsSystem {
    pub fn new() -> Self {
        Self {
            gravity: Point3D::new(0.0, 9.81, 0.0),
            states: HashMap::new(),
            world: StaticWorld::default(),
            spheres: BTreeMap::new(),
        }
    }

    /// Register or replace a body. Replacing a body clears its collision opt-in.
    pub fn register(&mut self, id: CellId, state: PhysicsState) {
        self.spheres.remove(&id.0);
        self.states.insert(id, state);
    }

    pub fn unregister(&mut self, id: CellId) -> Option<PhysicsState> {
        self.spheres.remove(&id.0);
        self.states.remove(&id)
    }

    /// Explicit opt-in: the sphere's centre is the body's current world position.
    /// This does not enable dynamic/dynamic contacts.
    pub fn set_sphere(&mut self, id: CellId, radius: f32) -> bool {
        if !self.states.get(&id).is_some_and(|s| !s.is_static)
            || !radius.is_finite()
            || !(0.001..=100.0).contains(&radius)
        {
            return false;
        }
        self.spheres.insert(id.0, radius);
        true
    }

    /// Static collision accepts bounded world-space AABBs and inward-facing planes.
    /// Returns false without disturbing previous geometry on invalid replacement.
    pub fn register_static_collider(&mut self, id: CellId, collider: Collider) -> bool {
        let valid = match &collider {
            Collider::Aabb { min, max } => {
                in_world(*min)
                    && in_world(*max)
                    && xyz(*min).into_iter().zip(xyz(*max)).all(|(a, b)| a < b)
            }
            Collider::Plane { point, normal } => {
                let len = normal.length();
                in_world(*point) && len.is_finite() && len >= 1e-6
            }
            Collider::Sphere { .. } => false,
        };
        if valid {
            self.world.colliders.insert(id.0, collider);
            self.world.dirty = true;
        }
        valid
    }

    pub fn remove_static_collider(&mut self, id: CellId) -> bool {
        let removed = self.world.colliders.remove(&id.0).is_some();
        self.world.dirty |= removed;
        removed
    }

    /// Call at level load to keep lazy rebuild work out of the first simulation tick.
    pub fn prepare_static_world(&mut self) {
        self.world.rebuild();
    }

    pub fn sweep_sphere(
        &self,
        start: Point3D,
        end: Point3D,
        radius: f32,
    ) -> Option<(CellId, CollisionEvent)> {
        if !in_world(start) || !in_world(end) || !radius.is_finite() || radius < 0.0 {
            return None;
        }
        self.world.first(start, end, radius, false, &mut 0)
    }

    pub fn tick(&mut self, dt: f32) {
        self.step(dt);
    }

    pub fn step(&mut self, dt: f32) -> StepReport {
        self.step_observed(dt, |_| {})
    }

    /// Bounded semi-implicit step. Stable contact ordering is by body ID and
    /// collider ID for equal TOIs. The callback is for replay/diagnostics.
    pub fn step_observed(&mut self, dt: f32, mut observe: impl FnMut(ContactTrace)) -> StepReport {
        let mut report = StepReport::default();
        if !dt.is_finite() || dt <= 0.0 || dt > MAX_STEP || !finite(self.gravity) {
            return report;
        }
        report.accepted = true;
        if !self.spheres.is_empty() {
            self.prepare_static_world();
        }
        for (&id, &radius) in &self.spheres {
            if let Some(state) = self.states.get_mut(&CellId(id)) {
                let Some(velocity) = integrated(state, self.gravity, dt) else {
                    report.invalid_bodies += usize::from(!state.is_static);
                    continue;
                };
                if !in_world(state.position)
                    || !in_world(velocity)
                    || !in_world(state.position + velocity * dt)
                    || !state.material.restitution.is_finite()
                    || !state.material.friction.is_finite()
                {
                    report.invalid_bodies += 1;
                    continue;
                }
                let mut motion = SphereMotion {
                    center: state.position,
                    velocity,
                    radius,
                    bounce: state.material.restitution.clamp(0.0, 1.0),
                    friction: state.material.friction.clamp(0.0, 1.0),
                };
                motion.advance(CellId(id), &self.world, dt, &mut report, &mut observe);
                state.velocity = motion.velocity;
                state.position = motion.center;
                state.acceleration = Point3D::zero();
            }
        }
        for (id, state) in &mut self.states {
            if self.spheres.contains_key(&id.0) || state.is_static {
                continue;
            }
            if let Some(v) = integrated(state, self.gravity, dt) {
                state.position += v * dt;
                state.velocity = v;
                state.acceleration = Point3D::zero();
            } else {
                report.invalid_bodies += 1;
            }
        }
        report
    }

    pub fn get_deltas(&self) -> HashMap<CellId, Point3D> {
        self.states
            .iter()
            .filter(|(_, s)| !s.is_static)
            .map(|(id, s)| (*id, s.position))
            .collect()
    }
}

fn integrated(s: &PhysicsState, gravity: Point3D, dt: f32) -> Option<Point3D> {
    let v = s.velocity + (s.acceleration + gravity) * dt;
    if !s.is_static && finite(v) && finite(s.position + v * dt) {
        Some(v)
    } else {
        None
    }
}

struct SphereMotion {
    center: Point3D,
    velocity: Point3D,
    radius: f32,
    bounce: f32,
    friction: f32,
}

impl SphereMotion {
    fn advance(
        &mut self,
        body: CellId,
        world: &StaticWorld,
        dt: f32,
        report: &mut StepReport,
        observe: &mut impl FnMut(ContactTrace),
    ) {
        let mut remaining = dt;
        for impact in 0..=MAX_IMPACTS {
            let end = self.center + self.velocity * remaining;
            if !in_world(end) {
                break;
            }
            let Some((collider, hit)) = world.first(
                self.center,
                end,
                self.radius,
                true,
                &mut report.narrow_tests,
            ) else {
                self.center = end;
                return;
            };
            if impact == MAX_IMPACTS {
                break;
            }
            let normal_velocity = self.velocity.dot(&hit.normal);
            let incoming = (-normal_velocity).max(0.0);
            let corrected = hit.point + hit.normal * (self.radius + contact_skin(hit.point));
            if !in_world(corrected) {
                break;
            }
            self.center = corrected;
            remaining *= 1.0 - hit.t;
            report.contacts += 1;
            observe(ContactTrace {
                body,
                collider,
                time: dt - remaining,
                point: hit.point,
                normal: hit.normal,
                incoming_normal_speed: incoming,
            });
            if incoming > 0.0 {
                let restitution = if incoming < MIN_BOUNCE_SPEED {
                    0.0
                } else {
                    self.bounce
                };
                let tangent = self.velocity - hit.normal * normal_velocity;
                let tangent_speed = tangent.length();
                let drop = self.friction * (1.0 + restitution) * incoming;
                let kept = if tangent_speed > drop {
                    1.0 - drop / tangent_speed
                } else {
                    0.0
                };
                self.velocity = tangent * kept + hit.normal * (incoming * restitution);
            }
        }
        // A trapped sphere must not spend its untested remainder or retain
        // energy at an unresolved contact. Telemetry makes this visible.
        self.velocity = Point3D::zero();
        report.limited_bodies += 1;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn point(x: f32, y: f32, z: f32) -> Point3D {
        Point3D::new(x, y, z)
    }

    #[test]
    fn broad_phase_matches_unindexed_queries_after_static_edits() {
        let mut world = PhysicsSystem::new();
        for i in 0..256 {
            let (x, z) = ((i % 16) as f32 * 1.5, (i / 16) as f32 * 1.4);
            assert!(world.register_static_collider(
                CellId(i),
                Collider::Aabb {
                    min: point(x, 0., z),
                    max: point(x + 0.35, 1., z + 0.35)
                }
            ));
        }
        let cases: Vec<_> = (0..310)
            .map(|i| {
                let x = (i * 37 % 239) as f32 / 10.;
                let z = (i * 43 % 217) as f32 / 10.;
                (
                    point(x, 0.8, z),
                    point(23.9 - x, 0.35, 21.7 - z),
                    (i % 16) as f32 / 70.,
                )
            })
            .collect();
        let query = |world: &PhysicsSystem| {
            cases
                .iter()
                .map(|&(start, end, r)| world.sweep_sphere(start, end, r))
                .collect::<Vec<_>>()
        };
        let before = query(&world);
        world.prepare_static_world();
        assert_eq!(before, query(&world));
        assert!(world.remove_static_collider(CellId(12)));
        assert!(!world.remove_static_collider(CellId(12)));
        assert!(world.register_static_collider(
            CellId(12),
            Collider::Aabb {
                min: point(-2., -2., -2.),
                max: point(-1., -1., -1.)
            }
        ));
        assert!(!world.register_static_collider(CellId(12), Collider::Sphere { radius: 10. }));
        let updated = query(&world);
        world.prepare_static_world();
        assert_eq!(updated, query(&world));
    }

    #[test]
    fn impossible_plane_trap_reports_budget_exhaustion() {
        let mut world = PhysicsSystem::new();
        world.gravity = Point3D::zero();
        assert!(world.register_static_collider(
            CellId(1),
            Collider::Plane {
                point: Point3D::zero(),
                normal: point(1., 0., 0.)
            }
        ));
        assert!(world.register_static_collider(
            CellId(2),
            Collider::Plane {
                point: point(0.1, 0., 0.),
                normal: point(-1., 0., 0.)
            }
        ));
        let id = CellId(99);
        let mut state = PhysicsState::new(1.);
        state.velocity = point(0., 0., 5.);
        world.register(id, state);
        assert!(world.set_sphere(id, 0.25));
        let report = world.step(1. / 60.);
        assert_eq!(report.contacts, MAX_IMPACTS);
        assert_eq!(report.limited_bodies, 1);
        assert_eq!(world.states[&id].position.z, 0.);
        assert_eq!(world.states[&id].velocity, Point3D::zero());
    }
}

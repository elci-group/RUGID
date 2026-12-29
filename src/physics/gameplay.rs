//! Explicit opt-in continuous sphere contacts. Not the default RDF solver.
//! Positions are metres; velocities m/s; Y-up unless the caller chooses otherwise.
use crate::{cell::CellId, geometry3d::Point3D};
use std::collections::BTreeMap;

type Vec3 = [f64; 3];
const ZERO: Vec3 = [0.; 3];
const SKIN: f64 = 1e-7;
const EPS: f64 = 1e-10;
const MAX_BODIES: usize = 1024;
const MAX_PLANES: usize = 16;
const MAX_EVENTS: usize = 512;
const MAX_SCAN: usize = 100_000;

fn xyz(p: Point3D) -> Vec3 {
    [p.x.into(), p.y.into(), p.z.into()]
}
fn point(p: Vec3) -> Point3D {
    Point3D::new(p[0] as f32, p[1] as f32, p[2] as f32)
}
fn add(a: Vec3, b: Vec3) -> Vec3 {
    [a[0] + b[0], a[1] + b[1], a[2] + b[2]]
}
fn sub(a: Vec3, b: Vec3) -> Vec3 {
    add(a, scale(b, -1.))
}
fn scale(a: Vec3, s: f64) -> Vec3 {
    [a[0] * s, a[1] * s, a[2] * s]
}
fn dot(a: Vec3, b: Vec3) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}
fn length(a: Vec3) -> f64 {
    dot(a, a).sqrt()
}
fn in_domain(p: Vec3) -> bool {
    p.into_iter().all(|v| v.abs() <= 100_000.)
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum StepError {
    InvalidInput,
    Capacity,
    ContactBudget,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct SphereDesc {
    pub position: Point3D,
    pub velocity: Point3D,
    pub radius: f32,
    /// Kilograms. Zero anchors a sphere and requires zero velocity.
    pub mass: f32,
    pub restitution: f32,
    pub friction: f32,
}

#[derive(Clone, Copy)]
struct Body {
    p: Vec3,
    v: Vec3,
    r: f64,
    inv: f64,
    bounce: f64,
    mu: f64,
}

#[derive(Clone, Copy)]
struct Plane {
    p: Vec3,
    n: Vec3,
    bounce: f64,
    mu: f64,
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum ContactKind {
    Pair(CellId),
    Plane(CellId),
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct Contact {
    pub body: CellId,
    pub other: ContactKind,
    pub seconds: f64,
    /// Points from the other shape towards body.
    pub normal: Point3D,
    pub normal_impulse_ns: f64,
}

#[derive(Clone, Debug, Default, PartialEq)]
pub struct StepReport {
    pub contacts: Vec<Contact>,
    pub scanned_pairs: usize,
}

#[derive(Default)]
pub struct GameplayWorld {
    bodies: BTreeMap<u64, Body>,
    planes: BTreeMap<u64, Plane>,
    gravity: Vec3,
}

fn coefficients(bounce: f32, friction: f32) -> bool {
    (0. ..=1.).contains(&bounce) && (0. ..=2.).contains(&friction)
}

impl GameplayWorld {
    pub fn set_gravity(&mut self, gravity: Point3D) -> Result<(), StepError> {
        let g = xyz(gravity);
        if !in_domain(g) {
            return Err(StepError::InvalidInput);
        }
        self.gravity = g;
        Ok(())
    }

    pub fn insert(&mut self, id: CellId, d: SphereDesc) -> Result<(), StepError> {
        let (p, v) = (xyz(d.position), xyz(d.velocity));
        if !in_domain(p)
            || !in_domain(v)
            || !(0.001..=100.).contains(&d.radius)
            || !(0. ..=1_000_000.).contains(&d.mass)
            || (0. < d.mass && d.mass < 0.001)
            || (d.mass == 0. && v != ZERO)
            || !coefficients(d.restitution, d.friction)
        {
            return Err(StepError::InvalidInput);
        }
        if self.bodies.len() == MAX_BODIES && !self.bodies.contains_key(&id.0) {
            return Err(StepError::Capacity);
        }
        let inv = if d.mass == 0. {
            0.
        } else {
            1. / f64::from(d.mass)
        };
        self.bodies.insert(
            id.0,
            Body {
                p,
                v,
                r: d.radius.into(),
                inv,
                bounce: d.restitution.into(),
                mu: d.friction.into(),
            },
        );
        Ok(())
    }

    pub fn remove(&mut self, id: CellId) -> bool {
        self.bodies.remove(&id.0).is_some()
    }

    pub fn add_plane(
        &mut self,
        id: CellId,
        position: Point3D,
        inward_normal: Point3D,
        restitution: f32,
        friction: f32,
    ) -> Result<(), StepError> {
        let (p, n) = (xyz(position), xyz(inward_normal));
        if !in_domain(p)
            || !in_domain(n)
            || length(n) < 1e-8
            || !coefficients(restitution, friction)
        {
            return Err(StepError::InvalidInput);
        }
        if self.planes.len() == MAX_PLANES && !self.planes.contains_key(&id.0) {
            return Err(StepError::Capacity);
        }
        self.planes.insert(
            id.0,
            Plane {
                p,
                n: scale(n, 1. / length(n)),
                bounce: restitution.into(),
                mu: friction.into(),
            },
        );
        Ok(())
    }

    pub fn state(&self, id: CellId) -> Option<(Point3D, Point3D)> {
        self.bodies.get(&id.0).map(|b| (point(b.p), point(b.v)))
    }

    pub fn set_velocity(&mut self, id: CellId, velocity: Point3D) -> Result<(), StepError> {
        let v = xyz(velocity);
        let b = self.bodies.get_mut(&id.0).ok_or(StepError::InvalidInput)?;
        if b.inv == 0. || !in_domain(v) {
            return Err(StepError::InvalidInput);
        }
        b.v = v;
        Ok(())
    }

    /// A deterministic, bounded, event-driven step. On error the full step
    /// rolls back, including gravity. Never skip unchecked remaining travel.
    pub fn step(&mut self, dt: f64) -> Result<StepReport, StepError> {
        if !(0. < dt && dt <= 0.1) {
            return Err(StepError::InvalidInput);
        }
        let ids: Vec<_> = self.bodies.keys().copied().collect();
        let mut bodies: Vec<_> = self.bodies.values().copied().collect();
        for b in &mut bodies {
            if b.inv > 0. {
                b.v = add(b.v, scale(self.gravity, dt));
            }
        }
        let planes: Vec<_> = self.planes.iter().map(|(&i, &p)| (i, p)).collect();
        let mut scratch = Vec::with_capacity(bodies.len());
        let mut report = StepReport::default();
        let mut remaining = dt;
        while let Some(hit) = first_hit(
            &bodies,
            &planes,
            remaining,
            &mut scratch,
            &mut report.scanned_pairs,
        )? {
            if report.contacts.len() >= MAX_EVENTS {
                return Err(StepError::ContactBudget);
            }
            advance(&mut bodies, hit.t);
            remaining = (remaining - hit.t).max(0.);
            let a = hit.a;
            let (id, kind, n, j) = match hit.other {
                Other::Pair(b) => {
                    let (mut left, mut right) = (bodies[a], bodies[b]);
                    let diff = sub(left.p, right.p);
                    let distance = length(diff);
                    let speed = sub(left.v, right.v);
                    let n = if distance > EPS {
                        scale(diff, 1. / distance)
                    } else if length(speed) > EPS {
                        scale(speed, -1. / length(speed))
                    } else {
                        [1., 0., 0.]
                    };
                    let weight = left.inv + right.inv;
                    let distance_fix = (left.r + right.r - distance).max(0.) + SKIN;
                    left.p = add(left.p, scale(n, distance_fix * left.inv / weight));
                    right.p = sub(right.p, scale(n, distance_fix * right.inv / weight));
                    let (impulse, j) = impulse(
                        n,
                        speed,
                        weight,
                        left.bounce.min(right.bounce),
                        (left.mu * right.mu).sqrt(),
                    );
                    left.v = add(left.v, scale(impulse, left.inv));
                    right.v = sub(right.v, scale(impulse, right.inv));
                    (bodies[a], bodies[b]) = (left, right);
                    (ids[a], ContactKind::Pair(CellId(ids[b])), n, j)
                }
                Other::Plane(k) => {
                    let (pid, p) = planes[k];
                    let b = &mut bodies[a];
                    let d = dot(sub(b.p, p.p), p.n);
                    b.p = add(b.p, scale(p.n, (b.r - d).max(0.) + SKIN));
                    let (impulse, j) = impulse(
                        p.n,
                        b.v,
                        b.inv,
                        b.bounce.min(p.bounce),
                        (b.mu * p.mu).sqrt(),
                    );
                    b.v = add(b.v, scale(impulse, b.inv));
                    (ids[a], ContactKind::Plane(CellId(pid)), p.n, j)
                }
            };
            report.contacts.push(Contact {
                body: CellId(id),
                other: kind,
                seconds: dt - remaining,
                normal: point(n),
                normal_impulse_ns: j,
            });
        }
        advance(&mut bodies, remaining);
        if bodies.iter().any(|b| !in_domain(b.p) || !in_domain(b.v)) {
            return Err(StepError::InvalidInput);
        }
        for (&id, b) in ids.iter().zip(bodies) {
            self.bodies.insert(id, b);
        }
        Ok(report)
    }
}

fn advance(bodies: &mut [Body], dt: f64) {
    for b in bodies {
        b.p = add(b.p, scale(b.v, dt));
    }
}

fn impulse(
    normal: Vec3,
    rel: Vec3,
    inverse_mass: f64,
    restitution: f64,
    friction: f64,
) -> (Vec3, f64) {
    let vn = dot(rel, normal);
    if vn >= 0. {
        return (ZERO, 0.);
    }
    let e = if vn > -0.5 { 0. } else { restitution };
    let j = -(1. + e) * vn / inverse_mass;
    let tangent = sub(rel, scale(normal, vn));
    let speed = length(tangent);
    let slip = if speed > EPS {
        scale(tangent, -(speed / inverse_mass).min(friction * j) / speed)
    } else {
        ZERO
    };
    (add(scale(normal, j), slip), j)
}

fn sphere_time(a: Body, b: Body, limit: f64) -> Option<f64> {
    let p = sub(a.p, b.p);
    let v = sub(a.v, b.v);
    let r = a.r + b.r;
    let c = dot(p, p) - r * r;
    let approach = dot(p, v);
    if c <= 0. {
        return (c < -EPS || approach < -EPS).then_some(0.);
    }
    if approach >= 0. {
        return None;
    }
    let vv = dot(v, v);
    if vv <= EPS {
        return None;
    }
    // Calculate miss distance at the line's closest point rather than
    // subtracting large squared terms in the discriminant.
    let near = add(p, scale(v, -approach / vv));
    let clearance = r * r - dot(near, near);
    if clearance <= 0. {
        return None;
    } // pure tangency transfers no impulse
    let t = c / (-approach + (vv * clearance).sqrt());
    (0. <= t && t <= limit).then_some(t)
}

fn plane_time(a: Body, plane: Plane, limit: f64) -> Option<f64> {
    let gap = dot(sub(a.p, plane.p), plane.n) - a.r;
    let vn = dot(a.v, plane.n);
    if gap <= 0. {
        return (gap < -EPS || vn < -EPS).then_some(0.);
    }
    if vn >= -EPS {
        return None;
    }
    let t = -gap / vn;
    (t <= limit).then_some(t)
}

#[derive(Clone, Copy, PartialEq, Eq, PartialOrd, Ord)]
enum Other {
    Plane(usize),
    Pair(usize),
}
#[derive(Clone, Copy)]
struct Hit {
    t: f64,
    a: usize,
    other: Other,
}

fn spend(scanned: &mut usize) -> Result<(), StepError> {
    *scanned += 1;
    if *scanned > MAX_SCAN {
        Err(StepError::ContactBudget)
    } else {
        Ok(())
    }
}

fn first_hit(
    bodies: &[Body],
    planes: &[(u64, Plane)],
    dt: f64,
    bounds: &mut Vec<(f64, f64, usize)>,
    scanned: &mut usize,
) -> Result<Option<Hit>, StepError> {
    let mut result: Option<Hit> = None;
    let mut record = |a: usize, other: Other, time: Option<f64>| {
        if let Some(t) = time
            && result.is_none_or(|h| {
                t.total_cmp(&h.t)
                    .then((a, other).cmp(&(h.a, h.other)))
                    .is_lt()
            })
        {
            result = Some(Hit { t, a, other });
        }
    };
    let (mut low, mut high) = ([f64::INFINITY; 3], [f64::NEG_INFINITY; 3]);
    for b in bodies {
        for k in 0..3 {
            let end = b.p[k] + dt * b.v[k];
            low[k] = low[k].min(end.min(b.p[k]) - b.r);
            high[k] = high[k].max(end.max(b.p[k]) + b.r);
        }
    }
    let axis = (0..3)
        .max_by(|&a, &b| (high[a] - low[a]).total_cmp(&(high[b] - low[b])))
        .expect("three sweep axes");
    bounds.clear();
    for (i, b) in bodies.iter().copied().enumerate() {
        let end = b.p[axis] + dt * b.v[axis];
        bounds.push((
            end.min(b.p[axis]) - b.r - SKIN,
            end.max(b.p[axis]) + b.r + SKIN,
            i,
        ));
        if b.inv > 0. {
            for (k, &(_, p)) in planes.iter().enumerate() {
                spend(scanned)?;
                record(i, Other::Plane(k), plane_time(b, p, dt));
            }
        }
    }
    bounds.sort_unstable_by(|a, b| a.0.total_cmp(&b.0).then(a.2.cmp(&b.2)));
    for (i, &(_, right, k)) in bounds.iter().enumerate() {
        for &(left, _, j) in &bounds[i + 1..] {
            if left > right {
                break;
            }
            spend(scanned)?;
            let (a, b) = (k.min(j), k.max(j));
            if bodies[a].inv == 0. && bodies[b].inv == 0. {
                continue;
            }
            let touches = (0..3).filter(|&k| k != axis).all(|axis| {
                let (aa, bb) = (bodies[a], bodies[b]);
                let (pa, pb) = (aa.p[axis], bb.p[axis]);
                let (ea, eb) = (pa + aa.v[axis] * dt, pb + bb.v[axis] * dt);
                let radius = aa.r + bb.r + SKIN;
                pa.min(ea) <= pb.max(eb) + radius && pb.min(eb) <= pa.max(ea) + radius
            });
            if touches {
                record(a, Other::Pair(b), sphere_time(bodies[a], bodies[b], dt));
            }
        }
    }
    Ok(result)
}

#[cfg(test)]
#[path = "gameplay_tests.rs"]
mod tests;

//! Position-based active human rig. SI units, Y up, +Z forward.
//! Each call to step advances one fixed tick. Keep one Body per actor.
use crate::geometry3d::Point3D;
use nalgebra::{Matrix3, Vector3};
pub type V = Vector3<f32>;
pub const DT: f32 = 1.0 / 120.0;
pub const N: usize = 17;
pub type Pose = [V; N];
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
#[repr(usize)]
pub enum Joint {
    Pelvis,
    Chest,
    Head,
    LHip,
    LKnee,
    LHeel,
    LToe,
    RHip,
    RKnee,
    RHeel,
    RToe,
    LShoulder,
    LElbow,
    LHand,
    RShoulder,
    RElbow,
    RHand,
}
pub const FEET: [usize; 4] = [5, 6, 9, 10];
const WEIGHTS: [f32; N] = [
    14., 23., 8., 6., 8., 2., 1., 6., 8., 2., 1., 5., 3., 1.5, 5., 3., 1.5,
];
const LINKS: [(usize, usize); 26] = [
    (0, 1),
    (1, 2),
    (0, 3),
    (0, 7),
    (3, 7),
    (3, 1),
    (7, 1),
    (3, 4),
    (4, 5),
    (5, 6),
    (7, 8),
    (8, 9),
    (9, 10),
    (1, 11),
    (1, 14),
    (11, 14),
    (0, 11),
    (0, 14),
    (11, 12),
    (12, 13),
    (14, 15),
    (15, 16),
    (11, 3),
    (14, 7),
    (2, 11),
    (2, 14),
];
// Chord bounds expressed as minimum and maximum included angles in degrees.
const LIMITS: [(usize, usize, usize, f32, f32); 6] = [
    (3, 4, 5, 34., 179.),
    (7, 8, 9, 34., 179.),
    (11, 12, 13, 28., 179.),
    (14, 15, 16, 28., 179.),
    (4, 5, 6, 48., 138.),
    (8, 9, 10, 48., 138.),
];
#[derive(Clone, Copy, Debug)]
pub struct Plane {
    pub normal: V,
    pub offset: f32,
    pub friction: f32,
}
impl Default for Plane {
    fn default() -> Self {
        Self {
            normal: V::y(),
            offset: 0.,
            friction: 0.85,
        }
    }
}
#[derive(Clone, Copy, Debug)]
pub struct Intent {
    /// Desired joint positions. Translation cancels in the internal drive.
    pub pose: Pose,
    pub effort: f32,
    /// [flexion, extension] for L/R knees, L/R elbows, L/R ankles.
    pub recruit: [[f32; 2]; 6],
    /// External compliant attachments, e.g. handlebars or pedals.
    pub anchors: [Option<V>; N],
}
#[derive(Clone, Copy, Debug)]
pub struct Report {
    pub com: V,
    pub velocity: V,
    pub capture: V,
    pub margin: Option<f32>,
    pub contact_mask: u32,
    pub reactions_ns: Pose,
    pub anchor_ns: Pose,
    pub max_strain: f32,
    pub drive_work_j: f32,
    pub torque_nm: [f32; 6],
}
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Error {
    InvalidInput,
    Unstable,
}
#[derive(Clone, Copy, Debug)]
pub struct Body {
    rest: Pose,
    p: Pose,
    v: Pose,
    m: [f32; N],
    r: [f32; N],
    strength: [f32; N],
    fatigue: [f32; N],
    groups: [[f32; 2]; 6],
    reserve: [[f32; 2]; 6],
    activation: f32,
    contacts: u32,
    lengths: [f32; 26],
    bounds: [(f32, f32); 6],
}
fn valid(v: V) -> bool {
    v.iter().all(|x| x.is_finite() && x.abs() < 10000.)
}
fn unit(x: f32) -> bool {
    (0.0..=1.0).contains(&x)
}
fn cap(x: V, max: f32) -> V {
    x * (max / x.norm().max(1e-8)).min(1.)
}
fn centre(p: &Pose, m: &[f32; N]) -> V {
    p.iter().zip(m).fold(V::zeros(), |s, (x, w)| s + x * *w) / m.iter().sum::<f32>()
}
impl Body {
    pub fn new(height: f32, kg: f32, origin: V) -> Result<Self, Error> {
        if !(0.8..=2.6).contains(&height) || !(15.0..=300.).contains(&kg) || !valid(origin) {
            return Err(Error::InvalidInput);
        }
        let s = height / 1.8;
        let rest = [
            [0., 0.96, 0.],
            [0., 1.42, 0.],
            [0., 1.69, 0.02],
            [-0.11, 0.94, 0.],
            [-0.14, 0.51, 0.075],
            [-0.15, 0.06, -0.04],
            [-0.15, 0.05, 0.16],
            [0.11, 0.94, 0.],
            [0.14, 0.51, 0.075],
            [0.15, 0.06, -0.04],
            [0.15, 0.05, 0.16],
            [-0.21, 1.46, 0.],
            [-0.29, 1.16, -0.04],
            [-0.3, 0.9, 0.09],
            [0.21, 1.46, 0.],
            [0.29, 1.16, -0.04],
            [0.3, 0.9, 0.09],
        ]
        .map(|q| V::from(q) * s);
        let lengths = LINKS.map(|(a, b)| (rest[a] - rest[b]).norm());
        let bounds = LIMITS.map(|(a, b, c, lo, hi)| {
            let u = (rest[a] - rest[b]).norm();
            let v = (rest[b] - rest[c]).norm();
            let chord = |d: f32| (u * u + v * v - 2. * u * v * d.to_radians().cos()).sqrt();
            (chord(lo), chord(hi))
        });
        Ok(Self {
            rest,
            p: rest.map(|x| x + origin),
            v: [V::zeros(); N],
            m: WEIGHTS.map(|w| kg * w / WEIGHTS.iter().sum::<f32>()),
            r: [
                0.13, 0.16, 0.11, 0.09, 0.075, 0.06, 0.05, 0.09, 0.075, 0.06, 0.05, 0.09, 0.06,
                0.055, 0.09, 0.06, 0.055,
            ]
            .map(|x| x * s),
            strength: [1.; N],
            fatigue: [0.; N],
            groups: [[0.; 2]; 6],
            reserve: [[1.; 2]; 6],
            activation: 1.,
            contacts: 0,
            lengths,
            bounds,
        })
    }
    pub fn standing(&self) -> Intent {
        Intent {
            pose: self.rest,
            effort: 1.,
            recruit: [[0.; 2]; 6],
            anchors: [None; N],
        }
    }
    pub fn pose(&self) -> &Pose {
        &self.p
    }
    pub fn points(&self) -> [Point3D; N] {
        self.p.map(|v| Point3D::new(v.x, v.y, v.z))
    }
    pub fn fatigue(&self) -> &[f32; N] {
        &self.fatigue
    }
    pub fn capacity(&mut self, j: Joint, k: f32) -> Result<(), Error> {
        if !unit(k) {
            return Err(Error::InvalidInput);
        }
        self.strength[j as usize] = k;
        Ok(())
    }
    pub fn impulse(&mut self, j: Joint, ns: V) -> Result<(), Error> {
        let i = j as usize;
        if !valid(ns) || (self.v[i] + ns / self.m[i]).norm() > 80. {
            return Err(Error::InvalidInput);
        }
        self.v[i] += ns / self.m[i];
        Ok(())
    }
    /// Up to eight simultaneous static half spaces. Invalid ticks roll back.
    pub fn step(&mut self, target: &Intent, planes: &[Plane]) -> Result<Report, Error> {
        if !unit(target.effort)
            || !target.recruit.iter().flatten().all(|&x| unit(x))
            || !target
                .pose
                .iter()
                .chain(target.anchors.iter().flatten())
                .all(|&v| valid(v))
            || planes.len() > 8
            || planes.iter().any(|p| {
                !valid(p.normal)
                    || (p.normal.norm_squared() - 1.).abs() > 1e-4
                    || !(0.0..=3.).contains(&p.friction)
                    || !(-10000.0..=10000.).contains(&p.offset)
            })
        {
            return Err(Error::InvalidInput);
        }
        let mut next = *self;
        let result = next.solve(target, planes);
        if result.max_strain > 0.25
            || next.v.iter().any(|v| !valid(*v) || v.norm() > 100.)
            || next.p.iter().any(|v| !valid(*v))
        {
            return Err(Error::Unstable);
        }
        *self = next;
        Ok(result)
    }
    /// Simplified opposing muscle groups. A positive torque opens the included angle.
    /// Apply J^T tau to all three points so each group conserves total wrench.
    fn muscles(&mut self, t: &Intent, drive: &mut Pose) -> [f32; 6] {
        let mut output = [0.; 6];
        for (k, &(a, b, c, lo, hi)) in LIMITS.iter().enumerate() {
            let u = self.p[a] - self.p[b];
            let v = self.p[c] - self.p[b];
            let Some(axis) = u.cross(&v).try_normalize(1e-6) else {
                continue;
            };
            let left = u.cross(&axis) / u.norm_squared();
            let right = axis.cross(&v) / v.norm_squared();
            let omega = left.dot(&(self.v[a] - self.v[b])) + right.dot(&(self.v[c] - self.v[b]));
            let angle = u.angle(&v).to_degrees();
            let q = ((angle - lo) / (hi - lo)).clamp(0., 1.);
            let peak = [125., 125., 42., 42., 70., 70.][k] * self.m.iter().sum::<f32>() / 75.;
            for side in 0..2 {
                let sign = if side == 0 { -1. } else { 1. };
                let excite = t.recruit[k][side] * t.effort;
                let active = &mut self.groups[k][side];
                let tau = if excite > *active { 0.025 } else { 0.065 };
                *active += (excite - *active) * (1. - (-DT / tau).exp());
                let reserve = &mut self.reserve[k][side];
                *reserve = (*reserve
                    + DT * (0.085 * (1. - *active) * (1. - *reserve) - 0.14 * *active * *reserve))
                    .clamp(0., 1.);
                let shortening = (sign * omega / 12.).clamp(-1., 1.);
                let speed = if shortening >= 0. {
                    (1. - shortening) / (1. + 2. * shortening)
                } else {
                    1. - 0.35 * shortening
                };
                let length = (-2. * (q - 0.5).powi(2)).exp();
                output[k] += sign * peak * length * speed * *active * *reserve * self.strength[b];
            }
            let f = left * output[k];
            let g = right * output[k];
            drive[a] += f;
            drive[c] += g;
            drive[b] -= f + g;
        }
        output
    }
    fn solve(&mut self, t: &Intent, planes: &[Plane]) -> Report {
        let old = self.p;
        let com = centre(&old, &self.m);
        let vel = centre(&self.v, &self.m);
        let goal = centre(&t.pose, &self.m);
        let mut drive = [V::zeros(); N];
        let mut anchor_ns = drive;
        let mut reactions_ns = drive;
        let mut inertia = Matrix3::zeros();
        let mut torque = V::zeros();
        let mut work = 0.;
        self.activation += (t.effort - self.activation)
            * (1.
                - (-DT
                    / if t.effort > self.activation {
                        0.035
                    } else {
                        0.07
                    })
                .exp());
        let supported = FEET.iter().any(|i| self.contacts & (1 << i) != 0);
        let gravity = V::new(0., -9.81, 0.);
        // Anticipate ground reaction by moving pressure towards a falling COM.
        let total = self.m.iter().sum::<f32>();
        let mid = FEET.iter().map(|&i| old[i]).sum::<V>() / 4.;
        let desired = mid + goal - FEET.iter().map(|&i| t.pose[i]).sum::<V>() / 4.;
        let cop = com + (com - desired) * 1.6 + vel * 0.84;
        let mut pressure = [0.; N];
        if supported {
            let lateral = (old[9] + old[10] - old[5] - old[6]) * 0.5;
            let forward = (old[6] + old[10] - old[5] - old[9]) * 0.5;
            let weight = |axis: V| {
                (0.5 + (cop - mid).dot(&axis) / axis.norm_squared().max(0.0001)).clamp(0., 1.)
            };
            let right = weight(lateral);
            let toe = weight(forward);
            for i in FEET {
                pressure[i] = if i >= 9 { right } else { 1. - right }
                    * if i == 6 || i == 10 { toe } else { 1. - toe };
            }
        }
        for i in 0..N {
            let r = old[i] - com;
            let rate = self.v[i] - vel;
            let mut a = (t.pose[i] - goal - r) * 1450. - rate * 62.;
            if supported {
                a += gravity * (total * pressure[i] / self.m[i] - 1.)
            }
            let available = self.activation * self.strength[i] * (1. - 0.75 * self.fatigue[i]);
            let limit = if FEET.contains(&i) { 600. } else { 85. };
            drive[i] = cap(a, limit * available) * self.m[i];
            let load = drive[i].norm() / (self.m[i] * limit);
            self.fatigue[i] = (self.fatigue[i]
                + DT * (0.16 * load * load - 0.055 * (1. - load) * self.fatigue[i]))
                .clamp(0., 1.);
            inertia += (Matrix3::identity() * r.norm_squared() - r * r.transpose()) * self.m[i];
            torque += r.cross(&drive[i]);
        }
        // Project actuator forces into the zero resultant force and torque subspace.
        let acc = drive.iter().copied().sum::<V>() / self.m.iter().sum::<f32>();
        let torque_nm = self.muscles(t, &mut drive);
        let alpha = inertia.try_inverse().unwrap_or_default() * torque;
        for i in 0..N {
            let f = drive[i] - (acc + alpha.cross(&(old[i] - com))) * self.m[i];
            work += f.dot(&(self.v[i] - vel)).max(0.) * DT;
            if let Some(point) = t.anchors[i] {
                anchor_ns[i] = cap(
                    (point - old[i]) * 6500. - self.v[i] * 130.,
                    850. * self.strength[i],
                ) * DT;
            }
            self.v[i] += (gravity + f / self.m[i]) * DT + anchor_ns[i] / self.m[i];
            self.p[i] += self.v[i] * DT;
        }
        let mut lambda = [0.; 26];
        let mut normal = [[0.; N]; 8];
        let mut tangent = [[V::zeros(); N]; 8];
        self.contacts = 0;
        for pass in 0..16 {
            for k in 0..LINKS.len() {
                let j = if pass % 2 == 0 {
                    k
                } else {
                    LINKS.len() - 1 - k
                };
                let (a, b) = LINKS[j];
                self.constrain(a, b, self.lengths[j], 2e-8 / (DT * DT), &mut lambda[j]);
            }
            for (j, &(a, _, c, _, _)) in LIMITS.iter().enumerate() {
                let (lo, hi) = self.bounds[j];
                let d = (self.p[a] - self.p[c]).norm();
                if d < lo || d > hi {
                    self.constrain(a, c, d.clamp(lo, hi), 0., &mut 0.)
                }
            }
            // Non-neighbour sphere contacts.
            for i in 0..N {
                for j in 0..i {
                    let radius = self.r[i] + self.r[j];
                    if (self.p[i] - self.p[j]).norm_squared() < radius * radius
                        && !LINKS.contains(&(j, i))
                        && !LINKS.contains(&(i, j))
                    {
                        self.constrain(i, j, radius, 0., &mut 0.);
                    }
                }
            }
            for (k, plane) in planes.iter().enumerate() {
                let n = plane.normal;
                for i in 0..N {
                    let gap = n.dot(&self.p[i]) - plane.offset - self.r[i];
                    let prev = normal[k][i];
                    normal[k][i] = (prev - gap).max(0.);
                    self.p[i] += n * (normal[k][i] - prev);
                    let movement = self.p[i] - old[i];
                    let prior = tangent[k][i];
                    tangent[k][i] = cap(
                        prior - (movement - n * movement.dot(&n)),
                        plane.friction * normal[k][i],
                    );
                    self.p[i] += tangent[k][i] - prior;
                }
            }
        }
        for (k, plane) in planes.iter().enumerate() {
            for i in 0..N {
                reactions_ns[i] += (plane.normal * normal[k][i] + tangent[k][i]) * (self.m[i] / DT);
                if normal[k][i] > 1e-7 && plane.normal.y > 0.6 {
                    self.contacts |= 1 << i;
                }
            }
        }
        self.v = std::array::from_fn(|i| (self.p[i] - old[i]) / DT);
        let com = centre(&self.p, &self.m);
        let velocity = centre(&self.v, &self.m);
        let mut capture = com;
        let mut margin = None::<f32>;
        let mut ground = 0.;
        let mut count = 0.;
        for i in FEET {
            if self.contacts & (1 << i) != 0 {
                ground += self.p[i].y - self.r[i];
                count += 1.;
            }
        }
        if count > 0. {
            ground /= count;
            capture += velocity * ((com.y - ground).max(0.) / 9.81).sqrt();
            capture.y = ground;
            // Signed distance to the convex hull of contact discs, sampled in 32 directions.
            let mut boundary = f32::INFINITY;
            for k in 0..32 {
                let (s, c) = (k as f32 * std::f32::consts::TAU / 32.).sin_cos();
                let mut edge = f32::NEG_INFINITY;
                for i in FEET {
                    if self.contacts & (1 << i) != 0 {
                        edge = edge.max((self.p[i] - capture).dot(&V::new(c, 0., s)) + self.r[i]);
                    }
                }
                boundary = boundary.min(edge);
            }
            margin = Some(boundary);
        }
        let max_strain = LINKS
            .iter()
            .zip(self.lengths)
            .map(|(&(a, b), l)| ((self.p[a] - self.p[b]).norm() / l - 1.).abs())
            .fold(0., f32::max);
        Report {
            com,
            velocity,
            capture,
            margin,
            contact_mask: self.contacts,
            reactions_ns,
            anchor_ns,
            max_strain,
            drive_work_j: work,
            torque_nm,
        }
    }
    fn constrain(&mut self, a: usize, b: usize, length: f32, alpha: f32, lambda: &mut f32) {
        let d = self.p[a] - self.p[b];
        let len = d.norm();
        let n = if len > 1e-7 {
            d / len
        } else {
            (self.rest[a] - self.rest[b]).normalize()
        };
        let delta = (length - len - alpha * *lambda) / (1. / self.m[a] + 1. / self.m[b] + alpha);
        *lambda += delta;
        self.p[a] += n * (delta / self.m[a]);
        self.p[b] -= n * (delta / self.m[b]);
    }
}
#[derive(Clone, Copy, Debug)]
pub enum Limb {
    LeftLeg,
    RightLeg,
    LeftArm,
    RightArm,
}
impl Body {
    /// Set a two-link target with a world-space bend hint. Returns residual in metres.
    /// Supply endpoint and pole in the same coordinate frame as intent.pose.
    pub fn reach(&self, intent: &mut Intent, limb: Limb, end: V, pole: V) -> Result<f32, Error> {
        let k = limb as usize;
        let (a, b, c, _, _) = LIMITS[k];
        let start = intent.pose[a];
        if !valid(start) || !valid(end) || !valid(pole) {
            return Err(Error::InvalidInput);
        }
        let dir = (end - start)
            .try_normalize(1e-6)
            .ok_or(Error::InvalidInput)?;
        let side = pole - start;
        let bend = (side - dir * side.dot(&dir))
            .try_normalize(1e-5)
            .ok_or(Error::InvalidInput)?;
        let (lo, hi) = self.bounds[k];
        let d = (end - start).norm().clamp(lo, hi);
        let u = (self.rest[b] - self.rest[a]).norm_squared();
        let v = (self.rest[c] - self.rest[b]).norm_squared();
        let x = (u - v + d * d) / (2. * d);
        let next = start + dir * d;
        if k < 2 {
            intent.pose[c + 1] += next - intent.pose[c];
        }
        intent.pose[b] = start + dir * x + bend * (u - x * x).max(0.).sqrt();
        intent.pose[c] = next;
        Ok((end - next).norm())
    }
}
#[cfg(test)]
mod tests {
    use super::*;
    fn body() -> Body {
        Body::new(1.8, 75., V::zeros()).unwrap()
    }
    fn settle(b: &mut Body, n: usize) -> Report {
        let t = b.standing();
        let mut r = b.step(&t, &[Plane::default()]).unwrap();
        for _ in 1..n {
            r = b.step(&t, &[Plane::default()]).unwrap();
        }
        r
    }
    #[test]
    fn stance_and_load() {
        let mut b = body();
        let r = settle(&mut b, 2400);
        assert!(r.com.y > 1.04 && r.velocity.norm() < 0.002 && r.margin.unwrap() > 0.08);
        assert!(r.max_strain < 0.002);
        assert!((r.reactions_ns.iter().sum::<V>().y / DT - 75. * 9.81).abs() < 2.);
    }
    #[test]
    fn small_shove() {
        let mut b = body();
        settle(&mut b, 240);
        b.impulse(Joint::Chest, V::x() * 3.).unwrap();
        let r = settle(&mut b, 720);
        assert!(
            r.com.y > 1. && r.margin.unwrap() > 0.05 && r.velocity.norm() < 0.01,
            "{:?}",
            r.com
        );
    }
    #[test]
    fn free_flight() {
        let mut b = body();
        let mut t = b.standing();
        t.pose[13] += V::z() * 0.5;
        b.impulse(Joint::Chest, V::x() * 15.).unwrap();
        for i in 1..=60 {
            let r = b.step(&t, &[]).unwrap();
            assert!((r.velocity - V::new(0.2, -9.81 * DT * i as f32, 0.)).norm() < 0.002);
            assert!(r.margin.is_none());
        }
    }
    #[test]
    fn invalid_tick_is_atomic() {
        let mut b = body();
        let old = b;
        let mut t = b.standing();
        t.effort = f32::NAN;
        assert_eq!(b.step(&t, &[]).unwrap_err(), Error::InvalidInput);
        let impossible = Plane {
            offset: 3.,
            ..Plane::default()
        };
        assert_eq!(
            b.step(&b.standing(), &[impossible]).unwrap_err(),
            Error::Unstable
        );
        assert_eq!(b.p, old.p);
        assert_eq!(b.v, old.v);
        assert_eq!(b.fatigue, old.fatigue);
    }
    #[test]
    fn reach_and_pole() {
        let b = body();
        let mut t = b.standing();
        for limb in [Limb::LeftArm, Limb::RightArm, Limb::LeftLeg, Limb::RightLeg] {
            let (a, j, c, _, _) = LIMITS[limb as usize];
            let end = t.pose[a] + V::z() * 3.;
            assert!(b.reach(&mut t, limb, end, V::y() * 3.).unwrap() > 2.);
            for (x, y) in [(a, j), (j, c)] {
                assert!(
                    ((t.pose[x] - t.pose[y]).norm() - (b.rest[x] - b.rest[y]).norm()).abs() < 1e-5
                );
            }
        }
    }
    #[test]
    fn deterministic_replay() {
        let mut a = body();
        let mut b = a;
        for i in 0..300 {
            if i % 60 == 0 {
                for x in [&mut a, &mut b] {
                    x.impulse(Joint::Head, V::z() * 1.5).unwrap();
                }
            }
            settle(&mut a, 1);
            settle(&mut b, 1);
            assert_eq!(a.p, b.p);
        }
    }
    #[test]
    fn grip_release_and_capacity() {
        let mut b = body();
        let mut t = b.standing();
        t.anchors[13] = Some(t.pose[13] + V::z());
        let r = b.step(&t, &[]).unwrap();
        assert!((r.anchor_ns[13].norm() - 850. * DT).abs() < 1e-5);
        b.capacity(Joint::LHand, 0.).unwrap();
        assert_eq!(b.step(&t, &[]).unwrap().anchor_ns[13], V::zeros());
    }
    #[test]
    fn exertion_and_rest() {
        let mut b = body();
        let mut t = b.standing();
        t.pose[13] += V::y() * 1.5;
        for _ in 0..120 {
            b.step(&t, &[]).unwrap();
        }
        let peak = b.fatigue[13];
        assert!(peak > 0.05);
        t.effort = 0.;
        for _ in 0..240 {
            b.step(&t, &[]).unwrap();
        }
        assert!(b.fatigue[13] < peak);
    }
    #[test]
    fn passive_fall() {
        let mut b = body();
        let mut t = b.standing();
        t.effort = 0.;
        b.impulse(Joint::Chest, V::z() * 40.).unwrap();
        for _ in 0..480 {
            b.step(&t, &[Plane::default()]).unwrap();
        }
        assert!(b.p[1].y < 0.5);
        for i in 0..N {
            assert!(b.p[i].y >= b.r[i] - 1e-5);
        }
    }

    #[test]
    fn antagonists_and_injury() {
        let mut b = body();
        let mut t = b.standing();
        t.recruit[2] = [1., 0.];
        let mut other = b;
        let mut injured = b;
        injured.capacity(Joint::LElbow, 0.).unwrap();
        assert_eq!(injured.step(&t, &[]).unwrap().torque_nm[2], 0.);
        let r = b.step(&t, &[]).unwrap();
        assert!(r.torque_nm[2] < 0.);
        assert!((r.velocity - V::new(0., -9.81 * DT, 0.)).norm() < 0.0001);
        t.recruit[2] = [0., 1.];
        assert!(other.step(&t, &[]).unwrap().torque_nm[2] > 0.);
        let angle = |x: Body| (x.p[11] - x.p[12]).angle(&(x.p[13] - x.p[12]));
        assert!(angle(b) < angle(other));
    }
    #[test]
    fn high_effort_depletes_then_rest_restores() {
        let mut b = body();
        let mut t = b.standing();
        t.recruit[0] = [1., 1.];
        for _ in 0..240 {
            b.step(&t, &[Plane::default()]).unwrap();
        }
        let low = b.reserve[0][0];
        assert!(low < 0.8);
        settle(&mut b, 480);
        assert!(b.reserve[0][0] > low);
    }
    #[test]
    fn friction_cone() {
        let mut b = body();
        let plane = Plane {
            friction: 0.25,
            ..Plane::default()
        };
        b.impulse(Joint::Pelvis, V::x() * 18.).unwrap();
        for _ in 0..120 {
            let r = b.step(&b.standing(), &[plane]).unwrap();
            for f in r.reactions_ns {
                assert!(f.x.hypot(f.z) <= 0.25 * f.y + 1e-5);
            }
        }
    }
}

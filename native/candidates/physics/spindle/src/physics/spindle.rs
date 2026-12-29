//! Spindle P0: fixed-step, orthotropic woven-cloth patch with an edge fixture.
//! SI units, Y up. Presets are engineering starting points, not metrology.
#[path = "spindle/fixture.rs"]
pub mod fixture;

use std::ops::{Add, Mul, Sub};

#[repr(C)]
#[derive(Clone, Copy, Debug, Default, PartialEq)]
pub struct Vec3(pub f32, pub f32, pub f32);
impl Add for Vec3 {
    type Output = Self;
    fn add(self, b: Self) -> Self {
        Self(self.0 + b.0, self.1 + b.1, self.2 + b.2)
    }
}
impl Sub for Vec3 {
    type Output = Self;
    fn sub(self, b: Self) -> Self {
        Self(self.0 - b.0, self.1 - b.1, self.2 - b.2)
    }
}
impl Mul<f32> for Vec3 {
    type Output = Self;
    fn mul(self, s: f32) -> Self {
        Self(self.0 * s, self.1 * s, self.2 * s)
    }
}
impl Vec3 {
    pub fn dot(self, b: Self) -> f32 {
        self.0 * b.0 + self.1 * b.1 + self.2 * b.2
    }
    pub fn cross(self, b: Self) -> Self {
        Self(
            self.1 * b.2 - self.2 * b.1,
            self.2 * b.0 - self.0 * b.2,
            self.0 * b.1 - self.1 * b.0,
        )
    }
    pub fn norm(self) -> f32 {
        self.dot(self).sqrt()
    }
    fn finite(self) -> bool {
        self.0.is_finite() && self.1.is_finite() && self.2.is_finite()
    }
}

#[derive(Clone, Copy, Debug)]
pub struct WovenMaterial {
    pub name: &'static str,
    pub areal_density_kg_m2: f32,
    pub yarn_diameter_um: [f32; 2],
    pub yarns_per_cm: [f32; 2],
    pub tensile_n_per_m: [f32; 2],
    pub shear_n_per_m: f32,
    pub bend_surrogate_n_per_m: f32,
    pub normal_drag: f32,
    pub air_skin_drag: f32,
    pub dry_damping_per_s: f32,
    pub saturated_mass_gain: f32,
    pub saturated_stiffness_ratio: f32,
    pub wet_uptake: f32,
    pub drying_per_s: f32,
    pub dry_roughness: f32,
    pub saturated_roughness: f32,
    pub saturated_diffuse_ratio: f32,
}
pub const POLYESTER_FLAG: WovenMaterial = WovenMaterial {
    name: "polyester_flag_plain_p0",
    areal_density_kg_m2: 0.112,
    yarn_diameter_um: [125., 110.],
    yarns_per_cm: [26., 22.],
    tensile_n_per_m: [12500., 9500.],
    shear_n_per_m: 105.,
    bend_surrogate_n_per_m: 1.2,
    normal_drag: 1.02,
    air_skin_drag: 0.017,
    dry_damping_per_s: 0.46,
    saturated_mass_gain: 0.46,
    saturated_stiffness_ratio: 0.86,
    wet_uptake: 0.020,
    drying_per_s: 0.32,
    dry_roughness: 0.68,
    saturated_roughness: 0.43,
    saturated_diffuse_ratio: 0.78,
};
pub const COTTON_CANVAS: WovenMaterial = WovenMaterial {
    name: "cotton_canvas_plain_p0",
    areal_density_kg_m2: 0.285,
    yarn_diameter_um: [290., 260.],
    yarns_per_cm: [23., 20.],
    tensile_n_per_m: [18500., 15800.],
    shear_n_per_m: 265.,
    bend_surrogate_n_per_m: 4.8,
    normal_drag: 1.15,
    air_skin_drag: 0.024,
    dry_damping_per_s: 0.8,
    saturated_mass_gain: 0.95,
    saturated_stiffness_ratio: 0.74,
    wet_uptake: 0.026,
    drying_per_s: 0.18,
    dry_roughness: 0.83,
    saturated_roughness: 0.59,
    saturated_diffuse_ratio: 0.68,
};
pub const PRESETS: &[WovenMaterial] = &[POLYESTER_FLAG, COTTON_CANVAS];
#[derive(Clone, Copy, Debug, Default)]
pub struct Weather {
    pub wind_m_s: Vec3,
    pub turbulence_m_s: f32,
    pub rain_mm_h: f32,
    pub air_density_kg_m3: f32,
    pub evaporation_scale: f32,
}
impl Weather {
    pub fn still() -> Self {
        Self {
            air_density_kg_m3: 1.22,
            evaporation_scale: 1.,
            ..Self::default()
        }
    }
}

pub const STEP_SEC: f32 = 1. / 120.;
const SOLVER_PASSES: usize = 8;
#[derive(Clone, Copy)]
struct Link {
    a: usize,
    b: usize,
    rest: f32,
    compliance: f32,
    lambda: f32,
    axial: bool,
}
#[derive(Clone, Copy)]
struct Particle {
    p: Vec3,
    old: Vec3,
    v: Vec3,
    force: Vec3,
    inv_dry: f32,
    inv: f32,
    anchor: Vec3,
}
pub struct Flag {
    material: WovenMaterial,
    points: Vec<Particle>,
    links: Vec<Link>,
    triangles: Vec<[u32; 3]>,
    axial_count: usize,
    tethers: Vec<(usize, usize, f32)>,
    tick: u64,
    wet: f32,
    dry_mass_kg: f32,
}
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Error {
    Dimensions,
    BadMaterial,
    BadWeather,
    OutputLength,
}
#[derive(Clone, Copy, Debug)]
pub struct Stats {
    pub wet: f32,
    pub mass_kg: f32,
    pub max_stretch: f32,
    pub rms_stretch: f32,
    pub free_end: Vec3,
    pub kinetic_j: f32,
    pub max_pin_error_m: f32,
    pub all_finite: bool,
}
impl Flag {
    pub fn new(
        nx: usize,
        ny: usize,
        width: f32,
        height: f32,
        material: WovenMaterial,
    ) -> Result<Self, Error> {
        if !(3..=129).contains(&nx)
            || !(3..=97).contains(&ny)
            || !(0.1..=15.).contains(&width)
            || !(0.1..=15.).contains(&height)
        {
            return Err(Error::Dimensions);
        }
        let m = material;
        let positive = [
            m.areal_density_kg_m2,
            m.tensile_n_per_m[0],
            m.tensile_n_per_m[1],
            m.shear_n_per_m,
            m.bend_surrogate_n_per_m,
            m.saturated_stiffness_ratio,
            m.yarn_diameter_um[0],
            m.yarn_diameter_um[1],
            m.yarns_per_cm[0],
            m.yarns_per_cm[1],
        ];
        let nonnegative = [
            m.normal_drag,
            m.air_skin_drag,
            m.dry_damping_per_s,
            m.saturated_mass_gain,
            m.wet_uptake,
            m.drying_per_s,
            m.dry_roughness,
            m.saturated_roughness,
            m.saturated_diffuse_ratio,
        ];
        if positive
            .into_iter()
            .any(|x| !(0.001..=100000.).contains(&x))
            || nonnegative.into_iter().any(|x| !(0.0..=10.).contains(&x))
            || m.saturated_stiffness_ratio > 2.
            || [
                m.dry_roughness,
                m.saturated_roughness,
                m.saturated_diffuse_ratio,
            ]
            .into_iter()
            .any(|x| x > 1.)
        {
            return Err(Error::BadMaterial);
        }
        let (sx, sy) = (width / (nx - 1) as f32, height / (ny - 1) as f32);
        let (mut points, mut links, mut triangles) = (
            Vec::with_capacity(nx * ny),
            Vec::with_capacity(nx * ny * 6),
            Vec::with_capacity((nx - 1) * (ny - 1) * 2),
        );
        let idx = |x, y| y * nx + x;
        for y in 0..ny {
            for x in 0..nx {
                let anchor = Vec3(x as f32 * sx, -(y as f32) * sy, 0.);
                let p = anchor
                    + Vec3(
                        0.,
                        0.,
                        0.014
                            * (anchor.0 / width)
                            * (8. * anchor.1 / height + 3. * anchor.0 / width).sin(),
                    );
                let bx = if x == 0 || x == nx - 1 { 0.5 } else { 1. };
                let by = if y == 0 || y == ny - 1 { 0.5 } else { 1. };
                let inv_dry = if x == 0 {
                    0.
                } else {
                    1. / (m.areal_density_kg_m2 * sx * sy * bx * by)
                };
                points.push(Particle {
                    p,
                    old: p,
                    v: Vec3::default(),
                    force: Vec3::default(),
                    inv_dry,
                    inv: inv_dry,
                    anchor,
                });
            }
        }
        let mut link = |a, b, rest, k: f32, axial| {
            links.push(Link {
                a,
                b,
                rest,
                compliance: 1. / k,
                lambda: 0.,
                axial,
            })
        };
        for y in 0..ny {
            for x in 0..nx {
                let a = idx(x, y);
                if x + 1 < nx {
                    link(a, a + 1, sx, m.tensile_n_per_m[0] * sy / sx, true);
                }
                if y + 1 < ny {
                    link(a, a + nx, sy, m.tensile_n_per_m[1] * sx / sy, true);
                }
                if x + 1 < nx && y + 1 < ny {
                    let d = sx.hypot(sy);
                    let k = m.shear_n_per_m * (sx * sy) / (d * d);
                    link(a, a + nx + 1, d, k, false);
                    link(a + 1, a + nx, d, k, false);
                    triangles.push([a as u32, (a + nx) as u32, (a + 1) as u32]);
                    triangles.push([(a + 1) as u32, (a + nx) as u32, (a + nx + 1) as u32]);
                }
                if x + 2 < nx {
                    link(a, a + 2, 2. * sx, m.bend_surrogate_n_per_m * sy / sx, false);
                }
                if y + 2 < ny {
                    link(
                        a,
                        a + 2 * nx,
                        2. * sy,
                        m.bend_surrogate_n_per_m * sx / sy,
                        false,
                    );
                }
            }
        }
        links.sort_by_key(|l| !l.axial);
        let axial_count = links.iter().take_while(|l| l.axial).count();
        let mut tethers = Vec::new();
        for stride in [8, 4, 2] {
            for y in 0..ny {
                for x in 0..nx {
                    let a = idx(x, y);
                    if x % stride == 0 && x + stride < nx {
                        tethers.push((a, a + stride, 1.02 * sx * stride as f32));
                    }
                    if y % stride == 0 && y + stride < ny {
                        tethers.push((a, a + stride * nx, 1.02 * sy * stride as f32));
                    }
                }
            }
        }
        Ok(Self {
            material,
            points,
            links,
            triangles,
            axial_count,
            tethers,
            tick: 0,
            wet: 0.,
            dry_mass_kg: m.areal_density_kg_m2 * width * height,
        })
    }

    pub fn step(&mut self, w: Weather) -> Result<(), Error> {
        if !w.wind_m_s.finite()
            || w.wind_m_s.norm() > 55.
            || !(0.0..=20.).contains(&w.turbulence_m_s)
            || !(0.0..=300.).contains(&w.rain_mm_h)
            || !(0.25..=2.).contains(&w.air_density_kg_m3)
            || !(0.0..=4.).contains(&w.evaporation_scale)
        {
            return Err(Error::BadWeather);
        }
        let dt = STEP_SEC;
        let m = self.material;
        let t = self.tick as f32 * dt;
        self.tick = self.tick.saturating_add(1);
        let uptake = w.rain_mm_h * m.wet_uptake;
        let dry = m.drying_per_s * w.evaporation_scale * (1. - (w.rain_mm_h / 24.).min(0.85));
        let rate = uptake + dry;
        if rate > 0. {
            let equilibrium = uptake / rate;
            self.wet = equilibrium + (self.wet - equilibrium) * (-rate * dt).exp();
        }
        let mass = 1. + self.wet * m.saturated_mass_gain;
        let damp = (-m.dry_damping_per_s * (1. + self.wet * 1.25) * dt).exp();
        for p in &mut self.points {
            p.force = Vec3::default();
            p.inv = p.inv_dry / mass;
        }
        for &tri in &self.triangles {
            let [a, b, c] = tri.map(|i| i as usize);
            let (pa, pb, pc) = (self.points[a], self.points[b], self.points[c]);
            let area_vec = (pb.p - pa.p).cross(pc.p - pa.p);
            let n2 = area_vec.dot(area_vec);
            if n2 < 1e-16 {
                continue;
            }
            let mag = n2.sqrt();
            let n = area_vec * (1. / mag);
            let p = (pa.anchor + pb.anchor + pc.anchor) * (1. / 3.);
            let wind = w.wind_m_s
                + Vec3(
                    0.21 * (t * 4.38 - p.0 * 4.11).sin(),
                    0.32 * (t * 5.11 + p.1 * 5.3).sin(),
                    0.54 * (t * 7.91 - p.0 * 8.7 + p.1 * 3.).sin()
                        + 0.46 * (t * 11.76 - p.0 * 5.3 - p.1 * 5.1).sin(),
                ) * w.turbulence_m_s;
            let mut v = wind - (pa.v + pb.v + pc.v) * (1. / 3.);
            let speed = v.norm();
            if speed > 45. {
                v = v * (45. / speed);
            }
            let vn = v.dot(n);
            let tangent = v - n * vn;
            let f = (n * (m.normal_drag * vn * vn.abs())
                + tangent * (m.air_skin_drag * tangent.norm()))
                * (w.air_density_kg_m3 * mag / 12.);
            for i in [a, b, c] {
                self.points[i].force = self.points[i].force + f;
            }
        }
        for p in &mut self.points {
            p.old = p.p;
            if p.inv > 0. {
                let drag = p.force * p.inv;
                let drag_mag = drag.norm();
                // Bound the explicit impulse in under-resolved gusts.
                let accel = Vec3(0., -9.80665, 0.) + drag * (160. / drag_mag.max(160.));
                p.p = p.p + (p.v * damp + accel * dt) * dt;
            } else {
                p.p = p.anchor;
            }
        }
        let compliance_scale =
            1. / ((1. + self.wet * (m.saturated_stiffness_ratio - 1.)) * dt * dt);
        for l in &mut self.links {
            l.lambda = 0.;
        }
        for sweep in 0..SOLVER_PASSES {
            for &(i, j, limit) in &self.tethers {
                let a = self.points[i];
                let b = self.points[j];
                let w = a.inv + b.inv;
                if w == 0. {
                    continue;
                }
                let diff = b.p - a.p;
                let l2 = diff.dot(diff);
                if l2 <= limit * limit {
                    continue;
                }
                let length = l2.sqrt();
                let d = diff * ((length - limit) / (length * w));
                self.points[i].p = a.p + d * a.inv;
                self.points[j].p = b.p - d * b.inv;
            }
            // Alternate traversal so one sweep direction cannot bias the free edge.
            for k in 0..self.links.len() {
                let i = if (sweep + self.tick as usize) & 1 == 0 {
                    k
                } else {
                    self.links.len() - 1 - k
                };
                let l = &mut self.links[i];
                let a = self.points[l.a];
                let b = self.points[l.b];
                let w = a.inv + b.inv;
                if w == 0. {
                    continue;
                }
                let diff = b.p - a.p;
                let length = diff.norm();
                if length < 1e-8 {
                    continue;
                }
                let alpha = l.compliance * compliance_scale;
                let dl = (-(length - l.rest) - alpha * l.lambda) / (w + alpha);
                l.lambda += dl;
                let d = diff * (dl / length);
                self.points[l.a].p = a.p - d * a.inv;
                self.points[l.b].p = b.p + d * b.inv;
            }
        }
        // Finish on yarn-length constraints so the softer bias and bend
        // surrogates cannot leave an arbitrary stretch at the hoist.
        for sweep in 0..16 {
            for k in 0..self.axial_count {
                let i = if (sweep + self.tick as usize) & 1 == 0 {
                    k
                } else {
                    self.axial_count - 1 - k
                };
                let l = self.links[i];
                let a = self.points[l.a];
                let b = self.points[l.b];
                let w = a.inv + b.inv;
                if w == 0. {
                    continue;
                }
                let diff = b.p - a.p;
                let length = diff.norm();
                let target = length.clamp(0.97 * l.rest, 1.03 * l.rest);
                if target == length || length < 1e-8 {
                    continue;
                }
                let d = diff * ((length - target) / (length * w));
                self.points[l.a].p = a.p + d * a.inv;
                self.points[l.b].p = b.p - d * b.inv;
            }
        }
        for p in &mut self.points {
            p.v = (p.p - p.old) * (1. / dt);
        }
        Ok(())
    }

    pub fn vertices(&self) -> impl ExactSizeIterator<Item = Vec3> + '_ {
        self.points.iter().map(|p| p.p)
    }
    pub fn triangles(&self) -> &[[u32; 3]] {
        &self.triangles
    }
    pub fn read_vertices(&self, out: &mut [Vec3]) -> Result<(), Error> {
        if out.len() != self.points.len() {
            return Err(Error::OutputLength);
        }
        for (v, p) in out.iter_mut().zip(&self.points) {
            *v = p.p;
        }
        Ok(())
    }
    pub fn wet(&self) -> f32 {
        self.wet
    }
    pub fn diffuse_scale(&self) -> f32 {
        1. + (self.material.saturated_diffuse_ratio - 1.) * self.wet
    }
    pub fn roughness(&self) -> f32 {
        self.material.dry_roughness
            + (self.material.saturated_roughness - self.material.dry_roughness) * self.wet
    }
    pub fn heap_bytes(&self) -> usize {
        self.points.capacity() * std::mem::size_of::<Particle>()
            + self.links.capacity() * std::mem::size_of::<Link>()
            + self.triangles.capacity() * std::mem::size_of::<[u32; 3]>()
            + self.tethers.capacity() * std::mem::size_of::<(usize, usize, f32)>()
    }
    pub fn stats(&self) -> Stats {
        let (mut max_stretch, mut sum_stretch, mut count) = (0f32, 0f32, 0);
        // Axial links are the stiff warp and weft families, classified at construction.
        for l in &self.links {
            if !l.axial {
                continue;
            }
            let stretch = ((self.points[l.a].p - self.points[l.b].p).norm() / l.rest - 1.).abs();
            max_stretch = max_stretch.max(stretch);
            sum_stretch += stretch * stretch;
            count += 1;
        }
        let mut out = Stats {
            wet: self.wet,
            mass_kg: self.dry_mass_kg * (1. + self.wet * self.material.saturated_mass_gain),
            max_stretch,
            rms_stretch: (sum_stretch / count.max(1) as f32).sqrt(),
            free_end: self.points.last().unwrap().p,
            kinetic_j: 0.,
            max_pin_error_m: 0.,
            all_finite: true,
        };
        for p in &self.points {
            if p.inv == 0. {
                out.max_pin_error_m = out.max_pin_error_m.max((p.p - p.anchor).norm());
            } else {
                out.kinetic_j += 0.5 * p.v.dot(p.v) / p.inv;
            }
            out.all_finite &= p.p.finite() && p.v.finite();
        }
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn specimen(material: WovenMaterial) -> Flag {
        Flag::new(13, 9, 1.5, 1., material).unwrap()
    }
    fn wet_weather() -> Weather {
        Weather {
            wind_m_s: Vec3(8., 0., 2.),
            turbulence_m_s: 2.,
            rain_mm_h: 24.,
            air_density_kg_m3: 1.22,
            evaporation_scale: 0.25,
        }
    }

    #[test]
    fn bounded_input_and_mesh() {
        assert!(matches!(
            Flag::new(2, 9, 1.5, 1., POLYESTER_FLAG),
            Err(Error::Dimensions)
        ));
        assert!(matches!(
            Flag::new(13, 9, f32::NAN, 1., POLYESTER_FLAG),
            Err(Error::Dimensions)
        ));
        let mut bad = POLYESTER_FLAG;
        bad.areal_density_kg_m2 = 0.;
        assert!(matches!(
            Flag::new(13, 9, 1.5, 1., bad),
            Err(Error::BadMaterial)
        ));
        let mut f = specimen(POLYESTER_FLAG);
        assert_eq!(f.vertices().len(), 117);
        assert_eq!(f.triangles().len(), 192);
        let [a, b, c] = f.triangles()[0];
        let q: Vec<_> = f.vertices().collect();
        assert!(
            (q[b as usize] - q[a as usize])
                .cross(q[c as usize] - q[a as usize])
                .2
                > 0.
        );
        let mut bad = wet_weather();
        bad.wind_m_s.2 = f32::NAN;
        assert_eq!(f.step(bad), Err(Error::BadWeather));
        assert!(f.vertices().eq(q));
        assert_eq!(f.read_vertices(&mut []), Err(Error::OutputLength));
    }
    #[test]
    fn gravity_and_fixed_hoist() {
        let mut f = specimen(POLYESTER_FLAG);
        let y = f.stats().free_end.1;
        for _ in 0..240 {
            f.step(Weather::still()).unwrap();
        }
        let s = f.stats();
        assert!(s.all_finite && s.free_end.1 < y - 0.1);
        assert_eq!(s.max_pin_error_m, 0.);
        assert!(s.max_stretch < 0.09);
        assert_eq!(s.wet, 0.);
    }
    #[test]
    fn deterministic_replay_and_wet_response() {
        let mut a = specimen(POLYESTER_FLAG);
        let mut b = specimen(POLYESTER_FLAG);
        let mut dry = specimen(POLYESTER_FLAG);
        let mut w = wet_weather();
        for _ in 0..480 {
            a.step(w).unwrap();
            b.step(w).unwrap();
            dry.step(Weather { rain_mm_h: 0., ..w }).unwrap();
        }
        assert!(a.vertices().eq(b.vertices()));
        let wet = a.wet();
        assert!(wet > 0.7 && wet < 1.);
        assert!(a.stats().mass_kg > dry.stats().mass_kg * 1.28);
        assert!(a.diffuse_scale() < dry.diffuse_scale() && a.roughness() < dry.roughness());
        assert!(!a.vertices().eq(dry.vertices()));
        w.rain_mm_h = 0.;
        w.evaporation_scale = 2.;
        for _ in 0..480 {
            a.step(w).unwrap();
        }
        assert!(a.wet() < wet * 0.15);
    }
    #[test]
    fn material_changes_motion_under_identical_wind() {
        let mut a = specimen(POLYESTER_FLAG);
        let mut b = specimen(COTTON_CANVAS);
        for _ in 0..400 {
            a.step(wet_weather()).unwrap();
            b.step(wet_weather()).unwrap();
        }
        assert!(b.stats().mass_kg > a.stats().mass_kg * 2.);
        assert!((a.stats().free_end - b.stats().free_end).norm() > 0.04);
    }
    #[test]
    fn rotating_strong_gusts_are_finite_and_pins_exact() {
        let mut f = specimen(POLYESTER_FLAG);
        for tick in 0..1200 {
            let a = tick as f32 * 0.009;
            f.step(Weather {
                wind_m_s: Vec3(20. * a.cos(), 1.5, 20. * a.sin()),
                rain_mm_h: if tick % 360 > 180 { 75. } else { 0. },
                turbulence_m_s: 5.,
                ..Weather::still()
            })
            .unwrap();
            let s = f.stats();
            assert!(s.all_finite && s.max_stretch < 0.35, "{tick}: {s:?}");
            assert_eq!(s.max_pin_error_m, 0.);
        }
    }
}

//! GLASS-001 P0: deterministic bounded transverse spring lattice, host qualification only.
pub const PANE: u8 = 1;
pub const FILM: u8 = 2;
pub const OPEN: u8 = 4;
pub const DEBRIS: u8 = 8;
pub const CRACKED: u8 = 16;
const Q: u16 = 65535;
const LIMIT: usize = 32;
#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Kind {
    Annealed,
    Tempered,
    Laminate,
}
impl Kind {
    pub fn name(self) -> &'static str {
        match self {
            Self::Annealed => "annealed",
            Self::Tempered => "tempered",
            Self::Laminate => "laminate",
        }
    }
}
#[derive(Clone, Copy)]
pub struct Config {
    pub kind: Kind,
    pub pitch: f64,
    pub mass: f64,
    pub spring: f64,
    pub resistance: f64,
    pub fail_opening: f64,
    pub rate: u16,
    pub damping: f64,
    pub film_spring: f64,
}
impl Config {
    pub fn fixture(kind: Kind) -> Self {
        // Synthetic fixture coefficients. Not measurements or RDF/atomistic calibrations.
        let (resistance, fail_opening, rate) = match kind {
            Kind::Tempered => (0.007, 0.31, 14000),
            _ => (0.004, 0.24, 8000),
        };
        Self {
            kind,
            pitch: 0.055,
            mass: 0.032,
            spring: 1750.,
            resistance,
            fail_opening,
            rate,
            damping: 0.8,
            film_spring: 220.,
        }
    }
}
#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Snapshot {
    pub cols: u16,
    pub rows: u16,
    pub generation: u32,
    pub cells: Vec<u8>,
    pub x_edges: Vec<u16>,
    pub y_edges: Vec<u16>,
}
impl Snapshot {
    pub fn aperture_q16(&self) -> u16 {
        ((self.cells.iter().filter(|&&x| x & OPEN != 0).count() * Q as usize) / self.cells.len())
            as u16
    }
    pub fn damage_q16(&self) -> u16 {
        (self
            .x_edges
            .iter()
            .chain(self.y_edges.iter())
            .map(|&x| x as usize)
            .sum::<usize>()
            / (self.x_edges.len() + self.y_edges.len())) as u16
    }
    pub fn hit_test(&self, x: usize, y: usize) -> Option<bool> {
        if x >= self.cols as usize || y >= self.rows as usize {
            None
        } else {
            Some(self.cells[y * self.cols as usize + x] & OPEN == 0)
        }
    }
    pub fn state(&self) -> &'static str {
        if self.cells.iter().any(|x| x & OPEN != 0) {
            "open"
        } else if self.cells.iter().any(|x| x & FILM != 0) {
            "retained"
        } else if self
            .x_edges
            .iter()
            .chain(self.y_edges.iter())
            .any(|&x| x > 0)
        {
            "cracked"
        } else {
            "intact"
        }
    }
}
#[derive(Clone, Copy)]
struct E {
    a: usize,
    b: usize,
    d: u16,
}
pub struct Grid {
    c: usize,
    r: usize,
    p: Config,
    edges: Vec<E>,
    u: Vec<f64>,
    v: Vec<f64>,
    f: Vec<f64>,
    states: Vec<u8>,
    fixed: Vec<bool>,
    reachable: Vec<bool>,
    generation: u32,
    queue: Vec<usize>,
    pub worked: f64,
    pub dissipated_proxy: f64,
    pub detached_kinetic: f64,
    last_tick: u32,
}
impl Grid {
    pub fn new(c: usize, r: usize, p: Config) -> Option<Self> {
        if !(3..=LIMIT).contains(&c)
            || !(3..=LIMIT).contains(&r)
            || [
                p.pitch,
                p.mass,
                p.spring,
                p.resistance,
                p.fail_opening,
                p.damping,
                p.film_spring,
            ]
            .iter()
            .any(|x| !x.is_finite() || *x <= 0.)
            || p.rate == 0
            || p.damping > 20.
            || p.spring > 2e5
            || p.mass < 0.002
            || p.fail_opening > 1.
            || p.pitch > 2.
            || p.film_spring > p.spring
        {
            return None;
        }
        let n = c * r;
        let mut edges = Vec::new();
        let mut fixed = vec![false; n];
        for y in 0..r {
            for x in 0..c {
                let a = y * c + x;
                fixed[a] = x == 0 || y == 0 || x + 1 == c || y + 1 == r;
                if x + 1 < c {
                    edges.push(E { a, b: a + 1, d: 0 });
                }
            }
        }
        for y in 0..r - 1 {
            for x in 0..c {
                let a = y * c + x;
                edges.push(E { a, b: a + c, d: 0 });
            }
        }
        Some(Self {
            c,
            r,
            p,
            edges,
            u: vec![0.; n],
            v: vec![0.; n],
            f: vec![0.; n],
            states: vec![PANE; n],
            fixed,
            reachable: vec![false; n],
            generation: 0,
            queue: Vec::with_capacity(n),
            worked: 0.,
            dissipated_proxy: 0.,
            detached_kinetic: 0.,
            last_tick: 0,
        })
    }
    pub fn displacement(&self, x: usize, y: usize) -> f64 {
        self.u[y * self.c + x]
    }
    pub fn snapshot(&self) -> Snapshot {
        let h = (self.c - 1) * self.r;
        Snapshot {
            cols: self.c as u16,
            rows: self.r as u16,
            generation: self.generation,
            cells: self.states.clone(),
            x_edges: self.edges[..h].iter().map(|e| e.d).collect(),
            y_edges: self.edges[h..].iter().map(|e| e.d).collect(),
        }
    }
    // Single writer. Exactly monotonically consecutive ticks and fixed dt. External force acts once.
    pub fn advance(&mut self, tick: u32, load: Option<(usize, usize, f64)>) -> bool {
        let dt = 0.0001;
        if Some(tick) != self.last_tick.checked_add(1) || self.generation == u32::MAX {
            return false;
        }
        if let Some((x, y, f)) = load {
            if x >= self.c || y >= self.r || !f.is_finite() || f.abs() > 2500. {
                return false;
            }
        }
        self.f.fill(0.);
        let mut change = false;
        let mut failure = false;
        for e in &mut self.edges {
            if (self.states[e.a] | self.states[e.b]) & OPEN != 0 {
                continue;
            }
            let delta = self.u[e.b] - self.u[e.a];
            let opening = delta.abs() / self.p.pitch;
            let energy = 0.5 * self.p.spring * delta * delta;
            if e.d < Q && energy > self.p.resistance && opening > self.p.fail_opening {
                let old = e.d;
                e.d = e.d.saturating_add(self.p.rate);
                self.dissipated_proxy += energy * f64::from(e.d - old) / f64::from(Q);
                change = true;
                failure |= e.d == Q;
                self.states[e.a] |= CRACKED;
                self.states[e.b] |= CRACKED;
            }
            let survival = f64::from(Q - e.d) / f64::from(Q);
            let k = self.p.spring * survival
                + if self.p.kind == Kind::Laminate {
                    self.p.film_spring * (1. - survival)
                } else {
                    0.
                };
            let f = delta * k;
            self.f[e.a] += f;
            self.f[e.b] -= f;
        }
        if let Some((x, y, f)) = load {
            let i = y * self.c + x;
            if self.states[i] & OPEN == 0 && !self.fixed[i] {
                self.f[i] += f;
                self.worked += f * self.v[i] * dt;
            }
        }
        for i in 0..self.u.len() {
            if !self.fixed[i] && self.states[i] & OPEN == 0 {
                self.v[i] += dt * (self.f[i] - self.p.damping * self.v[i]) / self.p.mass;
                self.u[i] += dt * self.v[i];
            }
        }
        if failure {
            self.classify();
        }
        if change {
            self.generation += 1;
        }
        self.last_tick = tick;
        true
    }
    fn classify(&mut self) {
        self.reachable.fill(false);
        self.queue.clear();
        for (i, &fixed) in self.fixed.iter().enumerate() {
            if fixed {
                self.reachable[i] = true;
                self.queue.push(i);
            }
        }
        let hx = (self.c - 1) * self.r;
        let mut head = 0;
        while head < self.queue.len() {
            let a = self.queue[head];
            head += 1;
            let y = a / self.c;
            let x = a % self.c;
            let mut include = |j: usize| {
                let e = self.edges[j];
                let b = if e.a == a { e.b } else { e.a };
                if e.d < Q && !self.reachable[b] && self.states[b] & OPEN == 0 {
                    self.reachable[b] = true;
                    self.queue.push(b);
                }
            };
            if x > 0 {
                include(y * (self.c - 1) + x - 1)
            }
            if x + 1 < self.c {
                include(y * (self.c - 1) + x)
            }
            if y > 0 {
                include(hx + (y - 1) * self.c + x)
            }
            if y + 1 < self.r {
                include(hx + y * self.c + x)
            }
        }
        for i in 0..self.states.len() {
            if self.reachable[i] || self.states[i] & OPEN != 0 {
                continue;
            }
            if self.p.kind == Kind::Laminate {
                self.states[i] = FILM | CRACKED;
                continue;
            }
            self.detached_kinetic += 0.5 * self.p.mass * self.v[i] * self.v[i];
            self.states[i] = OPEN | DEBRIS;
            self.u[i] = 0.;
            self.v[i] = 0.;
        }
    }
}

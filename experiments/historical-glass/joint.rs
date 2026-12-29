mod glass;
mod glass_rdf;
use glass::{Config, Grid, Kind, Snapshot};
use glass_rdf::Assembly;
use std::{io::Write, path::Path, time::Instant};

const STEPS: u32 = 420;
const FORCE_N: f64 = 1940.;

fn text(kind: Kind) -> &'static str {
    match kind {
        Kind::Annealed => include_str!("../fixtures/annealed.rdf"),
        Kind::Tempered => include_str!("../fixtures/tempered.rdf"),
        Kind::Laminate => include_str!("../fixtures/laminate.rdf"),
    }
}
fn name(k: glass_rdf::Kind) -> Kind {
    match k {
        glass_rdf::Kind::Annealed => Kind::Annealed,
        glass_rdf::Kind::Tempered => Kind::Tempered,
        glass_rdf::Kind::Laminate => Kind::Laminate,
    }
}
fn config(a: &Assembly) -> Config {
    let kind = name(a.kind);
    let pitch = a.pitch();
    let mass = a.surface_density() * pitch * pitch;
    let mut p = Config::fixture(kind);
    p.pitch = pitch;
    p.mass = mass;
    // The reference springs stand in for the unresolved shell response.
    // Change pane thickness/density in RDF and the lumped mass changes; no
    // elastic/contact/fracture coefficients have been calibrated atomistically.
    p
}
fn simulate(a: &Assembly, mut pass: impl FnMut(u32, &Snapshot)) -> Grid {
    let c = usize::from(a.columns);
    let r = usize::from(a.rows);
    let mut g = Grid::new(c, r, config(a)).expect("bounded parser profile fits the fixture");
    pass(0, &g.snapshot());
    let mut old = 0;
    for n in 1..=STEPS {
        let load = (20..34).contains(&n).then_some((c / 2, r / 2, FORCE_N));
        assert!(g.advance(n, load));
        let s = g.snapshot();
        if s.generation != old || n == STEPS {
            pass(n, &s);
            old = s.generation;
        }
    }
    g
}
fn raw(name: &str, s: &Snapshot, h: &mut impl Write) -> std::io::Result<()> {
    let csv = |q: &[u16]| q.iter().map(u16::to_string).collect::<Vec<_>>().join(",");
    let cells = s
        .cells
        .iter()
        .map(|a| format!("{a:02x}"))
        .collect::<String>();
    writeln!(
        h,
        "{name}\t{}\t{}\t{}\t{cells}\t{}\t{}",
        s.cols,
        s.rows,
        s.generation,
        csv(&s.x_edges),
        csv(&s.y_edges)
    )
}
fn optical(m: glass_rdf::Material) -> (f64, f64) {
    let b = (m.refractive_589 - 1.) / m.abbe / (0.4861f64.powi(-2) - 0.6563f64.powi(-2));
    (m.refractive_589 - b / 0.5893f64.powi(2), b)
}
fn emit_display(out: &Path, aa: &[Assembly]) -> std::io::Result<()> {
    let mut f = std::fs::File::create(out.join("display.txt"))?;
    writeln!(f, "GLASS-DISPLAY-1")?;
    for (name, l) in [
        ("annealed", &aa[0].layers[0]),
        ("tempered", &aa[1].layers[0]),
        ("film", &aa[2].layers[1]),
    ] {
        let (a, b) = optical(l.material);
        writeln!(
            f,
            "{name} {} {a:.12} {b:.12} {}",
            l.thickness, l.material.absorption_m
        )?;
    }
    Ok(())
}
fn main() -> Result<(), Box<dyn std::error::Error>> {
    let a: Vec<_> = [Kind::Annealed, Kind::Tempered, Kind::Laminate]
        .into_iter()
        .map(|k| glass_rdf::parse(text(k)))
        .collect::<Result<_, _>>()?;
    let o = std::env::args()
        .nth(1)
        .ok_or("path to output directory required")?;
    let o = Path::new(&o);
    std::fs::create_dir_all(o)?;
    emit_display(o, &a)?;
    let mut h = std::fs::File::create(o.join("snapshots.tsv"))?;
    let mut tr = std::fs::File::create(o.join("trace.csv"))?;
    writeln!(
        tr,
        "case,step,revision,state,aperture_q16,damage_q16,mass_per_cell_kg"
    )?;
    let mut final_state = Vec::new();
    for a in &a {
        let k = name(a.kind);
        let code = k.name();
        let mass = config(a).mass;
        let bytes = glass_rdf::encode(a);
        std::fs::write(o.join(format!("{code}.gpk")), &bytes)?;
        glass_rdf::admit(&std::fs::read(o.join(format!("{code}.gpk")))?, a)?;
        let mut first = false;
        let s = simulate(a, |tick, s| {
            writeln!(
                tr,
                "{code},{tick},{},{},{},{},{mass:.8}",
                s.generation,
                s.state(),
                s.aperture_q16(),
                s.damage_q16()
            )
            .unwrap();
            if tick == 0 || tick == STEPS {
                raw(&format!("{code}-{tick}-{}", s.state()), s, &mut h).unwrap();
            } else if !first && s.state() == "cracked" {
                raw(&format!("{code}-first-crack-{tick}"), s, &mut h).unwrap();
                first = true;
            }
        })
        .snapshot();
        let again = simulate(a, |_, _| {}).snapshot();
        assert_eq!(again, s);
        let cx = usize::from(s.cols) / 2;
        let cy = usize::from(s.rows) / 2;
        println!(
            "case={code} cell_mass_kg={mass:.8} final={} aperture_q16={} damage_q16={} center_probe_blocked={:?} revision={}",
            s.state(),
            s.aperture_q16(),
            s.damage_q16(),
            s.hit_test(cx, cy),
            s.generation
        );
        final_state.push(s);
    }
    for a in &a {
        let k = name(a.kind);
        let mut t = Vec::new();
        for _ in 0..100 {
            let c = usize::from(a.columns);
            let r = usize::from(a.rows);
            let mut g = Grid::new(c, r, config(a)).unwrap();
            let start = Instant::now();
            for i in 1..=STEPS {
                assert!(g.advance(i, (20..34).contains(&i).then_some((c / 2, r / 2, FORCE_N))));
            }
            t.push(start.elapsed().as_secs_f64() * 1000.);
            std::hint::black_box(g.snapshot());
        }
        t.sort_by(f64::total_cmp);
        println!(
            "bench={} fixtures=100 steps={} median_ms={:.4} p95_ms={:.4}",
            k.name(),
            STEPS,
            t[50],
            t[95]
        );
    }
    assert!(
        final_state[0].aperture_q16() > 0 && final_state[2].aperture_q16() == 0,
        "joint fixture did not demonstrate an opening vs retained film"
    );
    println!(
        "PASS: deterministic pack-derived mass and optical parameters, one structural authority, matched replay."
    );
    Ok(())
}

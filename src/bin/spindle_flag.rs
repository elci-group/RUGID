use rugid::physics::spindle::fixture::{FRAMES, PER_FRAME, settle, weather};
use rugid::physics::spindle::{
    COTTON_CANVAS, Flag, POLYESTER_FLAG, STEP_SEC, Weather, WovenMaterial,
};
use std::{
    fs::File,
    io::{self, BufWriter, Write},
    time::Instant,
};

fn f32le(w: &mut impl Write, x: f32) -> io::Result<()> {
    w.write_all(&x.to_le_bytes())
}
fn percentile(v: &[u128], q: f64) -> f64 {
    v[(((v.len() - 1) as f64 * q).ceil() as usize).min(v.len() - 1)] as f64 / 1e6
}
fn run(
    nx: usize,
    ny: usize,
    m: WovenMaterial,
    rain: bool,
    file: Option<&str>,
    trial: usize,
) -> io::Result<()> {
    let mut f = Flag::new(nx, ny, 1.5, 1.0, m).unwrap();
    settle(&mut f);
    let mut stream = if let Some(path) = file {
        let mut o = BufWriter::with_capacity(64 * 1024, File::create(path)?);
        o.write_all(b"SPN1")?;
        for x in [nx as u32, ny as u32, FRAMES as u32, 30] {
            o.write_all(&x.to_le_bytes())?;
        }
        Some(o)
    } else {
        None
    };
    let mut nanos = Vec::with_capacity(FRAMES * PER_FRAME);
    let mut stage_nanos = Vec::with_capacity(FRAMES * PER_FRAME / 4);
    let mut hash = 0xcbf29ce484222325u64;
    let (mut rms_sum, mut max_strain, mut peak_wet, mut pin_max, mut z_min, mut z_max) =
        (0., 0f32, 0f32, 0f32, f32::INFINITY, f32::NEG_INFINITY);
    let mut peak_speed = 0f32;
    let mut frame_last = f.stats().free_end;
    println!(
        "case material={} grid={}x{} vertices={} triangles={} heap_bytes={} object_bytes={} wet_weather={} trial={}",
        m.name,
        nx,
        ny,
        nx * ny,
        f.triangles().len(),
        f.heap_bytes(),
        std::mem::size_of::<Flag>(),
        rain,
        trial
    );
    for frame in 0..FRAMES {
        let mut w = Weather::still();
        for sub in 0..PER_FRAME {
            w = weather((frame * PER_FRAME + sub) as f32 * STEP_SEC, rain);
            let start = Instant::now();
            f.step(std::hint::black_box(w)).unwrap();
            let d = start.elapsed().as_nanos();
            nanos.push(d);
            stage_nanos.push(d);
        }
        let st = f.stats();
        assert!(
            st.all_finite && st.max_pin_error_m == 0. && st.max_stretch < 0.35,
            "unstable at {frame}: {st:?}"
        );
        z_min = z_min.min(st.free_end.2);
        z_max = z_max.max(st.free_end.2);
        peak_speed = peak_speed.max((st.free_end - frame_last).norm() * 30.);
        frame_last = st.free_end;
        rms_sum += st.rms_stretch;
        max_strain = max_strain.max(st.max_stretch);
        pin_max = pin_max.max(st.max_pin_error_m);
        peak_wet = peak_wet.max(st.wet);
        if let Some(o) = &mut stream {
            for x in [f.wet(), w.rain_mm_h, w.wind_m_s.0, w.wind_m_s.2] {
                f32le(o, x)?;
            }
        }
        for p in f.vertices() {
            for val in [p.0, p.1, p.2] {
                hash = (hash ^ val.to_bits() as u64).wrapping_mul(0x100000001b3);
                if let Some(o) = &mut stream {
                    f32le(o, val)?;
                }
            }
        }
        if (frame + 1) % 90 == 0 {
            stage_nanos.sort_unstable();
            println!(
                "stage={} ticks={} median_ms={:.4} p95_ms={:.4} p99_ms={:.4} wet={:.4} mass_g={:.3} end_x={:.4} end_y={:.4} end_z={:.4}",
                frame / 90,
                stage_nanos.len(),
                percentile(&stage_nanos, 0.50),
                percentile(&stage_nanos, 0.95),
                percentile(&stage_nanos, 0.99),
                st.wet,
                st.mass_kg * 1000.,
                st.free_end.0,
                st.free_end.1,
                st.free_end.2
            );
            stage_nanos.clear();
        }
    }
    if let Some(o) = &mut stream {
        o.flush()?;
    }
    nanos.sort_unstable();
    println!(
        "result ticks={} median_ms={:.4} p95_ms={:.4} p99_ms={:.4} worst_ms={:.4} mean_axial_rms_pct={:.3} max_sampled_axial_pct={:.3} max_pin_error_m={pin_max} max_wet={peak_wet:.5} free_end_z_min_m={z_min:.4} free_end_z_max_m={z_max:.4} peak_sampled_tip_speed_ms={peak_speed:.4} digest={hash:016x}",
        nanos.len(),
        percentile(&nanos, 0.50),
        percentile(&nanos, 0.95),
        percentile(&nanos, 0.99),
        percentile(&nanos, 1.0),
        100. * rms_sum / (FRAMES as f32),
        100. * max_strain
    );
    Ok(())
}
fn main() -> io::Result<()> {
    let args: Vec<_> = std::env::args().skip(1).collect();
    match args.as_slice() {
        [op, path] if op == "--export" => run(49, 33, POLYESTER_FLAG, true, Some(path), 0),
        [] | [_] if args.is_empty() || args[0] == "--bench" => {
            for trial in 1..=3 {
                for (nx, ny) in [(25, 17), (49, 33), (73, 49)] {
                    run(nx, ny, POLYESTER_FLAG, true, None, trial)?;
                }
            }
            run(49, 33, POLYESTER_FLAG, false, None, 1)?;
            run(49, 33, COTTON_CANVAS, true, None, 1)
        }
        _ => Err(io::Error::new(
            io::ErrorKind::InvalidInput,
            "usage: spindle_flag [--bench | --export PATH]",
        )),
    }
}

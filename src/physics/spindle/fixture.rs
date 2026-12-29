use super::{Flag, Vec3, Weather};

pub const FRAMES: usize = 360;
pub const PER_FRAME: usize = 4;
const SETTLING_TICKS: usize = 240;
fn mix(a: f32, b: f32, k: f32) -> f32 {
    a + (b - a) * k
}
fn smooth(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}
pub fn weather(t: f32, rain: bool) -> Weather {
    let gust = smooth((t - 2.65) / 0.65) * (1. - smooth((t - 8.7) / 1.3));
    let rain_burst = smooth((t - 5.9) / 0.35) * (1. - smooth((t - 8.7) / 0.4));
    let turn = smooth((t - 8.85) / 1.20);
    let pulse =
        0.54 * (t * 2.4).sin() + 0.28 * (t * 5.7 + 1.).sin() + 0.18 * (t * 10.3 + 0.024).sin();
    Weather {
        wind_m_s: Vec3(
            mix(3.1 + gust * (6.8 + 3.1 * pulse), 4.8, turn),
            0.25 * (t * 3.1).sin(),
            mix(0.98 + gust * (2.2 + 1.20 * pulse), -3.4, turn),
        ),
        turbulence_m_s: 0.9 + 2.0 * gust + 0.42 * turn,
        rain_mm_h: if rain { 24. * rain_burst } else { 0. },
        air_density_kg_m3: 1.22,
        evaporation_scale: 0.9 + turn * 0.9,
    }
}
pub fn settle(f: &mut Flag) {
    for i in 0..SETTLING_TICKS {
        let mut w = weather(0., false);
        w.wind_m_s = w.wind_m_s * smooth(i as f32 / SETTLING_TICKS as f32);
        w.turbulence_m_s *= smooth(i as f32 / SETTLING_TICKS as f32);
        f.step(w).expect("valid fixture weather");
    }
}

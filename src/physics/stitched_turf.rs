//! Sparse synthetic stitching for a living-grass hybrid; no rubber infill.
use super::*;
pub const STITCH_SPACING_M: f32 = 0.02;
pub const STITCH_DEPTH_M: f32 = 0.18;
const X: u32 = 5250;
const Y: u32 = 3400;
const X0: f32 = -52.5;
const Y0: f32 = -34.0;
const HIGH_M: f32 = 0.020;
const LOW_M: f32 = 0.015;

#[derive(Clone, Copy, Debug, Default)]
pub(super) struct StitchResponse {
    pub contacts: u32,
    pub normal_ns: f32,
    pub drag_ns: f32,
}
pub const STITCH_SITES: u64 = X as u64 * Y as u64;

pub(super) fn swept_stitches(
    seed: u64,
    mut from: V,
    mut to: V,
    radius: f32,
    dt: f32,
) -> StitchResponse {
    let mut out = StitchResponse::default();
    if from.z.min(to.z) >= radius + HIGH_M {
        return out;
    }
    from.z = from.z.max(radius);
    to.z = to.z.max(radius);
    let path = to - from;
    let len2 = squared(path);
    let window = (radius * radius - (radius - HIGH_M).max(0.0).powi(2)).sqrt();
    let cell = |v: f32, origin: f32, n: u32| {
        ((v - origin) / STITCH_SPACING_M)
            .floor()
            .clamp(0.0, n as f32) as u32
    };
    let x0 = cell(from.x.min(to.x) - window, X0, X);
    let x1 = cell(from.x.max(to.x) + window, X0, X - 1);
    let y0 = cell(from.y.min(to.y) - window, Y0, Y);
    let y1 = cell(from.y.max(to.y) + window, Y0, Y - 1);
    for y in y0..=y1 {
        for x in x0..=x1 {
            let id = u64::from(y) * u64::from(X) + u64::from(x);
            let h = unit(mix(seed ^ id), 0);
            let tip = V::new(
                X0 + (x as f32 + 0.5) * STITCH_SPACING_M,
                Y0 + (y as f32 + 0.5) * STITCH_SPACING_M,
                LOW_M + (HIGH_M - LOW_M) * h,
            );
            let rel = tip - from;
            let projection = if len2 > 1e-10 {
                rel.dot(&path) / len2
            } else {
                0.0
            };
            let d = from + path * projection.clamp(0.0, 1.0) - tip;
            let d2 = squared(d);
            if d2 >= radius * radius {
                continue;
            }
            let overlap = (radius - d2.sqrt()).min(tip.z * 0.6);
            let residence = if len2 > 1e-10 {
                let radial2 = (squared(rel) - projection * projection * len2).max(0.0);
                let half = ((radius * radius - radial2).max(0.0) / len2).sqrt();
                ((projection + half).min(1.0) - (projection - half).max(0.0)).clamp(0.0, 1.0)
            } else {
                1.0
            };
            // Effective compliant projection. These are trial coefficients for a
            // rooted fibre site, not measured polypropylene or product values.
            let k = (0.24 + 0.12 * h) * (STITCH_DEPTH_M / 0.18);
            let impulse = k * overlap * dt * residence;
            out.normal_ns += impulse * (d.z / radius).clamp(0.0, 1.0);
            out.drag_ns += 0.24 * impulse;
            out.contacts += 1;
        }
    }
    out
}

#[cfg(test)]
mod tests {
    use super::*;
    #[test]
    fn airborne_no_fibres_and_ground_path_contacts() {
        let r = 0.11;
        assert_eq!(
            swept_stitches(27, V::new(0., 0., 1.), V::new(0.02, 0., 1.), r, 1. / 60.).contacts,
            0
        );
        let a = swept_stitches(27, V::new(0., 0., r), V::new(0.06, 0., r), r, 1. / 60.);
        let b = swept_stitches(27, V::new(0., 0., r), V::new(0.06, 0., r), r, 1. / 60.);
        assert!(a.contacts > 0 && a.normal_ns > 0. && a.drag_ns > 0.);
        assert_eq!(a.contacts, b.contacts);
        assert_eq!(a.drag_ns, b.drag_ns);
    }
}

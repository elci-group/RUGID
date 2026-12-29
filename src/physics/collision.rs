/// Continuous Collision Detection (CCD) Module
///
/// Implements analytic collision detection using swept volumes to prevent tunneling.
/// Moving sphere queries against static planes and axis-aligned boxes.
use crate::geometry3d::Point3D;

#[derive(Clone, Debug, PartialEq)]
pub struct CollisionEvent {
    /// Time of impact (0.0 to 1.0, where 1.0 is full timestep)
    pub t: f32,
    /// Point of impact
    pub point: Point3D,
    /// Normal of the surface hit
    pub normal: Point3D,
}

#[derive(Clone, Debug)]
pub enum Collider {
    /// A static plane defined by a point and a normal
    Plane { point: Point3D, normal: Point3D },
    /// A bounded static box in world coordinates.
    Aabb { min: Point3D, max: Point3D },
    /// A sphere defined by a center (relative to body) and radius
    Sphere { radius: f32 },
}

/// Check for collision between a moving sphere and a static collider
/// start: Position at t=0
/// end: Position at t=1
/// radius: Radius of the moving sphere
/// collider: The static object to check against
pub fn check_continuous_collision(
    start: Point3D,
    end: Point3D,
    radius: f32,
    collider: &Collider,
) -> Option<CollisionEvent> {
    match collider {
        Collider::Plane { point, normal } => {
            check_swept_sphere_plane(start, end, radius, *point, *normal)
        }
        Collider::Aabb { min, max } => check_swept_sphere_aabb(start, end, radius, *min, *max),
        Collider::Sphere { .. } => {
            // TODO: Implement Sphere-Sphere CCD
            None
        }
    }
}

/// Partition the centre path where it crosses a box face coordinate. Between
/// crossings, its squared distance to the closest point on the box is a
/// quadratic. This sweeps the rounded box, unlike expanding a slab by the
/// radius on all axes, which falsely blocks paths near corners.
fn check_swept_sphere_aabb(
    start: Point3D,
    end: Point3D,
    radius: f32,
    min: Point3D,
    max: Point3D,
) -> Option<CollisionEvent> {
    fn xyz(p: Point3D) -> [f64; 3] {
        [p.x.into(), p.y.into(), p.z.into()]
    }
    fn point(p: [f64; 3]) -> Point3D {
        Point3D::new(p[0] as f32, p[1] as f32, p[2] as f32)
    }
    let (start, end, min, max) = (xyz(start), xyz(end), xyz(min), xyz(max));
    if !radius.is_finite()
        || radius < 0.0
        || start
            .iter()
            .chain(&end)
            .chain(&min)
            .chain(&max)
            .any(|v| !v.is_finite())
        || (0..3).any(|i| min[i] >= max[i])
    {
        return None;
    }
    let d: [f64; 3] = std::array::from_fn(|i| end[i] - start[i]);
    let at = |t: f64| -> [f64; 3] { std::array::from_fn(|i| d[i].mul_add(t, start[i])) };
    let contact = |t: f64| {
        let center = at(t);
        let mut closest = std::array::from_fn(|i| center[i].clamp(min[i], max[i]));
        let diff: [f64; 3] = std::array::from_fn(|i| center[i] - closest[i]);
        let len = diff.iter().map(|x| x * x).sum::<f64>().sqrt();
        let normal = if len > 0.0 {
            diff.map(|x| x / len)
        } else {
            // Initial overlap or radius-zero boundary hit. Pick the nearest
            // outward face with a stable axis/side tie break.
            let (mut distance, mut axis, mut sign) = (f64::INFINITY, 0, -1.0);
            for i in 0..3 {
                for (gap, side) in [(center[i] - min[i], -1.0), (max[i] - center[i], 1.0)] {
                    if gap < distance {
                        (distance, axis, sign) = (gap, i, side);
                    }
                }
            }
            closest[axis] = if sign < 0.0 { min[axis] } else { max[axis] };
            let mut n = [0.0; 3];
            n[axis] = sign;
            n
        };
        CollisionEvent {
            t: t as f32,
            point: point(closest),
            normal: point(normal),
        }
    };
    let radius2 = f64::from(radius).powi(2);
    let mut breaks = [0.0; 8];
    breaks[1] = 1.0;
    let mut n = 2;
    for i in 0..3 {
        if d[i] != 0.0 {
            for face in [min[i], max[i]] {
                let t = (face - start[i]) / d[i];
                if t > 0.0 && t < 1.0 {
                    breaks[n] = t;
                    n += 1;
                }
            }
        }
    }
    breaks[..n].sort_unstable_by(f64::total_cmp);
    for span in breaks[..n].windows(2) {
        let (lo, hi) = (span[0], span[1]);
        if lo == hi {
            continue;
        }
        let p = at(lo);
        let mid = at((lo + hi) * 0.5);
        let (mut a, mut b, mut c) = (0.0, 0.0, -radius2);
        let mut residual = [0.0; 3];
        let mut velocity = [0.0; 3];
        for i in 0..3 {
            let face = if mid[i] < min[i] {
                min[i]
            } else if mid[i] > max[i] {
                max[i]
            } else {
                continue;
            };
            let s = p[i] - face;
            residual[i] = s;
            velocity[i] = d[i];
            a += d[i] * d[i];
            b += s * d[i];
            c += s * s;
        }
        if c <= 0.0 {
            return Some(contact(lo));
        }
        if a > 0.0 && b < 0.0 {
            // Evaluate the polynomial vertex geometrically. Subtracting
            // b² - a*c can erase the miss distance on a long sweep.
            let vertex = -b / a;
            let vertex_dist2 = (0..3)
                .map(|i| velocity[i].mul_add(vertex, residual[i]).powi(2))
                .sum::<f64>();
            if vertex_dist2 <= radius2 {
                // Equivalent to (-b - sqrt(discriminant))/a, but avoids
                // cancellation when the sphere starts near the surface.
                let step = c / (-b + (a * (radius2 - vertex_dist2)).sqrt());
                if step <= hi - lo {
                    return Some(contact(lo + step));
                }
            }
        }
    }
    let end_distance2 = (0..3)
        .map(|i| (end[i] - end[i].clamp(min[i], max[i])).powi(2))
        .sum::<f64>();
    (end_distance2 <= radius2).then(|| contact(1.0))
}

/// Swept Sphere vs Plane Intersection
/// A swept sphere collides with a plane when the distance from the center to the plane is equal to the radius.
/// This is equivalent to intersecting a Ray (path of center) with a Plane shifted by the radius along the normal.
fn check_swept_sphere_plane(
    start: Point3D,
    end: Point3D,
    radius: f32,
    plane_point: Point3D,
    plane_normal: Point3D,
) -> Option<CollisionEvent> {
    let displacement = end - start;
    let normal = plane_normal.normalize();

    // 1. Check if we are already intersecting or behind the plane at start
    // Distance from start to plane
    let dist_start = (start - plane_point).dot(&normal);

    // If we are moving AWAY from the plane, ignore (backface culling / separating)
    if displacement.dot(&normal) > 0.0 {
        return None;
    }

    // If we started inside/behind, that's a static collision (t=0)
    // But for CCD, we usually care about entering.
    // If dist_start < radius, we are already colliding.
    if dist_start < radius {
        // Already penetrating. Return t=0.
        return Some(CollisionEvent {
            t: 0.0,
            point: start - normal * dist_start, // Project to plane
            normal,
        });
    }

    // 2. We want to find t where distance(P(t), plane) = radius
    // P(t) = start + displacement * t
    // (P(t) - plane_point) . normal = radius
    // (start + disp*t - plane_point) . normal = radius
    // (start - plane_point).normal + (disp.normal)*t = radius
    // dist_start + (disp.normal)*t = radius
    // t = (radius - dist_start) / (disp.normal)

    let denom = displacement.dot(&normal);

    if denom.abs() < 1e-6 {
        return None; // Parallel motion
    }

    let t = (radius - dist_start) / denom;

    if (0.0..=1.0).contains(&t) {
        let impact_center = start + displacement * t;
        let impact_point = impact_center - normal * radius;

        Some(CollisionEvent {
            t,
            point: impact_point,
            normal,
        })
    } else {
        None
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn doorway_aperture_and_jamb_have_distinct_contact() {
        let jamb = Collider::Aabb {
            min: Point3D::new(0.45, 0.0, -0.1),
            max: Point3D::new(0.55, 2.0, 0.1),
        };
        let sweep = |x| {
            check_continuous_collision(
                Point3D::new(x, 1.0, -1.0),
                Point3D::new(x, 1.0, 1.0),
                0.1,
                &jamb,
            )
        };
        assert!(sweep(0.33).is_none());
        let hit = sweep(0.5).unwrap();
        assert!((hit.t - 0.4).abs() < 1e-6);
        assert_eq!(hit.point, Point3D::new(0.5, 1.0, -0.1));
        assert_eq!(hit.normal, Point3D::new(0.0, 0.0, -1.0));
    }

    #[test]
    fn box_corner_rounding_and_edge_impact() {
        let unit = Collider::Aabb {
            min: Point3D::zero(),
            max: Point3D::new(1.0, 1.0, 1.0),
        };
        let sweep = |x, y| {
            check_continuous_collision(
                Point3D::new(x, y, -1.0),
                Point3D::new(x, y, 2.0),
                0.5,
                &unit,
            )
        };
        assert!(sweep(-0.4, -0.4).is_none()); // slab expansion would hit
        let hit = sweep(-0.3, 0.5).unwrap();
        assert!((hit.t - 0.2).abs() < 1e-6);
        assert_eq!(hit.point, Point3D::new(0.0, 0.5, 0.0));
        assert!((hit.normal.x + 0.6).abs() < 1e-6);
        assert!((hit.normal.z + 0.8).abs() < 1e-6);
        let tangent = sweep(-0.5, 0.5).unwrap();
        assert!((tangent.t - 1.0 / 3.0).abs() < 1e-6);
        assert!((tangent.normal.x + 1.0).abs() < 1e-6);
        assert!(tangent.normal.y.abs() < 1e-6 && tangent.normal.z.abs() < 1e-6);
        assert!(
            check_continuous_collision(
                Point3D::new(-0.4, -0.4, -1e12),
                Point3D::new(-0.4, -0.4, 1e12),
                0.5,
                &unit
            )
            .is_none()
        );
    }

    #[test]
    fn box_endpoint_overlap_and_input_validation() {
        let unit = Collider::Aabb {
            min: Point3D::zero(),
            max: Point3D::new(1.0, 1.0, 1.0),
        };
        let p = Point3D::new(0.5, 0.5, 0.5);
        let inside = check_continuous_collision(p, p, 0.1, &unit).unwrap();
        assert_eq!(inside.t, 0.0);
        assert_eq!(inside.normal, Point3D::new(-1.0, 0.0, 0.0));
        let from = Point3D::new(2.0, 0.5, 0.5);
        assert!(check_continuous_collision(from, from, 0.5, &unit).is_none());
        assert_eq!(
            check_continuous_collision(from, Point3D::new(1.5, 0.5, 0.5), 0.5, &unit)
                .unwrap()
                .t,
            1.0
        );
        assert_eq!(
            check_continuous_collision(from, Point3D::new(1.0, 0.5, 0.5), 0.0, &unit)
                .unwrap()
                .t,
            1.0
        );
        assert!(check_continuous_collision(p, from, f32::NAN, &unit).is_none());
        assert!(check_continuous_collision(p, from, -0.1, &unit).is_none());
        assert!(
            check_continuous_collision(p, from, 0.1, &Collider::Aabb { min: p, max: p }).is_none()
        );
    }

    #[test]
    fn test_swept_sphere_plane_hit() {
        let start = Point3D::new(0.0, 10.0, 0.0);
        let end = Point3D::new(0.0, -10.0, 0.0); // Moving down
        let radius = 1.0;

        // Plane at y=0, normal pointing up (0, 1, 0)
        let plane_point = Point3D::new(0.0, 0.0, 0.0);
        let plane_normal = Point3D::new(0.0, 1.0, 0.0);

        let result = check_swept_sphere_plane(start, end, radius, plane_point, plane_normal);

        assert!(result.is_some());
        let event = result.unwrap();

        // Should hit when center is at y=1.0 (radius distance)
        // Start y=10, End y=-10. Total dist 20.
        // Hit at y=1. Travel dist = 9.
        // t = 9 / 20 = 0.45
        assert!((event.t - 0.45).abs() < 0.001);
        assert!((event.point.y - 0.0).abs() < 0.001); // Touches plane surface
    }

    #[test]
    fn test_swept_sphere_plane_miss() {
        let start = Point3D::new(0.0, 10.0, 0.0);
        let end = Point3D::new(0.0, 5.0, 0.0); // Stops before hit
        let radius = 1.0;

        let plane_point = Point3D::new(0.0, 0.0, 0.0);
        let plane_normal = Point3D::new(0.0, 1.0, 0.0);

        let result = check_swept_sphere_plane(start, end, radius, plane_point, plane_normal);

        assert!(result.is_none());
    }
}

/// First contact of a swept sphere with an explicitly positioned static sphere,
/// returning the time as a fraction of the segment in [0, 1]. Starts in contact
/// return zero, including stationary or separating overlap. No impulses/bounce
/// are generated. F64 intermediates keep ordinary scene coordinates robust.
pub fn swept_sphere_static_sphere_time(
    start: Point3D,
    end: Point3D,
    moving_radius_m: f32,
    static_center: Point3D,
    static_radius_m: f32,
) -> Option<f32> {
    if !moving_radius_m.is_finite()
        || !static_radius_m.is_finite()
        || moving_radius_m <= 0.0
        || static_radius_m <= 0.0
    {
        return None;
    }
    let v = [
        end.x as f64 - start.x as f64,
        end.y as f64 - start.y as f64,
        end.z as f64 - start.z as f64,
    ];
    let d = [
        start.x as f64 - static_center.x as f64,
        start.y as f64 - static_center.y as f64,
        start.z as f64 - static_center.z as f64,
    ];
    let r = moving_radius_m as f64 + static_radius_m as f64;
    let dot = |x: [f64; 3], y: [f64; 3]| x[0] * y[0] + x[1] * y[1] + x[2] * y[2];
    let c = dot(d, d) - r * r;
    let a = dot(v, v);
    let b = dot(d, v);
    if !(c.is_finite() && a.is_finite() && b.is_finite()) {
        return None;
    }
    if c <= 0.0 {
        return Some(0.0);
    }
    if a == 0.0 || b >= 0.0 {
        return None;
    }
    let discriminant = b * b - a * c;
    if discriminant < 0.0 {
        return None;
    }
    // Stable entry root, avoiding subtraction of similarly large numbers.
    let t = c / (-b + discriminant.sqrt());
    (t <= 1.0).then_some(t as f32)
}

#[cfg(test)]
mod sphere_tests {
    use super::*;
    #[test]
    fn finds_fast_sweep_even_when_both_endpoints_are_far_away() {
        let hit = swept_sphere_static_sphere_time(
            Point3D::new(-10.0, 0.0, 0.0),
            Point3D::new(10.0, 0.0, 0.0),
            0.25,
            Point3D::zero(),
            0.25,
        );
        assert_eq!(hit, Some(0.475));
    }
    #[test]
    fn overlap_miss_and_bad_input() {
        let zero = Point3D::zero();
        let away = Point3D::new(2.0, 0.0, 0.0);
        assert_eq!(swept_sphere_static_sphere_time(zero, zero, 0.1, zero, 0.2), Some(0.0));
        assert_eq!(swept_sphere_static_sphere_time(away, away, 0.1, zero, 0.2), None);
        assert_eq!(swept_sphere_static_sphere_time(away, zero, 0.0, zero, 0.2), None);
        assert_eq!(swept_sphere_static_sphere_time(away, Point3D::new(f32::NAN, 0.0, 0.0), 0.1, zero, 0.2), None);
    }
}

//! Post-integration contact response for a sphere on a horizontal support.
use super::{Collider, check_continuous_collision};
use crate::geometry3d::Point3D;
use std::fmt;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum SurfaceError {
    InvalidParameters,
    InvalidStep,
}

impl fmt::Display for SurfaceError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        f.write_str(match self {
            Self::InvalidParameters => "invalid horizontal surface contact parameters",
            Self::InvalidStep => "non-finite sphere state or invalid timestep",
        })
    }
}
impl std::error::Error for SurfaceError {}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct SurfaceContact {
    pub swept_time_fraction: Option<f32>,
    pub bounced: bool,
}

/// An infinite, rigid horizontal support at `height_m`.
///
/// Rolling resistance is an effective constant tangential deceleration, not a
/// Coulomb sliding coefficient or a simulation of individual grass blades.
/// This discrete response projects the end position to the support, reflects
/// fast inward velocity, settles slow contact, and applies resistance for
/// the full step. It does not integrate the residual time after impact.
#[derive(Clone, Copy, Debug, PartialEq)]
pub struct HorizontalSurface {
    height_m: f32,
    restitution: f32,
    settle_below_mps: f32,
    rolling_decel_mps2: f32,
}

fn finite(p: Point3D) -> bool {
    p.x.is_finite() && p.y.is_finite() && p.z.is_finite()
}

impl HorizontalSurface {
    pub const fn new(
        height_m: f32,
        restitution: f32,
        settle_below_mps: f32,
        rolling_decel_mps2: f32,
    ) -> Result<Self, SurfaceError> {
        if !height_m.is_finite()
            || !restitution.is_finite()
            || restitution < 0.0
            || restitution > 1.0
            || !settle_below_mps.is_finite()
            || settle_below_mps < 0.0
            || !rolling_decel_mps2.is_finite()
            || rolling_decel_mps2 < 0.0
        {
            return Err(SurfaceError::InvalidParameters);
        }
        Ok(Self {
            height_m,
            restitution,
            settle_below_mps,
            rolling_decel_mps2,
        })
    }

    /// Call with a finite, bounded regime multiplier while keeping the base profile intact.
    pub(crate) fn scaled_rolling(mut self, factor: f32) -> Self {
        self.rolling_decel_mps2 *= factor;
        self
    }
    /// Resolve one integrated step in metres, metres/second and seconds.
    /// Returns `None` in free flight and makes no state changes on error.
    /// Call once per support/tick after advancing the physics body.
    pub fn resolve_sphere(
        self,
        previous_position: Point3D,
        position: &mut Point3D,
        velocity: &mut Point3D,
        radius_m: f32,
        dt_seconds: f32,
    ) -> Result<Option<SurfaceContact>, SurfaceError> {
        let support_z = self.height_m + radius_m;
        let drag_delta = self.rolling_decel_mps2 * dt_seconds;
        let speed = Point3D::new(velocity.x, velocity.y, 0.0).length();
        if !finite(previous_position)
            || !finite(*position)
            || !finite(*velocity)
            || !radius_m.is_finite()
            || radius_m <= 0.0
            || !dt_seconds.is_finite()
            || dt_seconds <= 0.0
            || !support_z.is_finite()
            || !drag_delta.is_finite()
            || !speed.is_finite()
        {
            return Err(SurfaceError::InvalidStep);
        }

        let sweep = check_continuous_collision(
            previous_position,
            *position,
            radius_m,
            &Collider::Plane {
                point: Point3D::new(0.0, 0.0, self.height_m),
                normal: Point3D::new(0.0, 0.0, 1.0),
            },
        );
        if sweep.is_none() && position.z >= support_z {
            return Ok(None);
        }

        position.z = support_z;
        let bounced = velocity.z < -self.settle_below_mps && self.restitution > 0.0;
        velocity.z = if bounced {
            -velocity.z * self.restitution
        } else {
            0.0
        };
        let tangent = Point3D::new(velocity.x, velocity.y, 0.0);
        *velocity += tangent.normalize() * -drag_delta.min(speed);
        Ok(Some(SurfaceContact {
            swept_time_fraction: sweep.map(|e| e.t),
            bounced,
        }))
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn p(x: f32, y: f32, z: f32) -> Point3D {
        Point3D::new(x, y, z)
    }
    const DT: f32 = 1.0 / 60.0;
    const R: f32 = 0.11;
    const TURF: HorizontalSurface = match HorizontalSurface::new(0.0, 0.56, 0.7, 1.3) {
        Ok(surface) => surface,
        Err(_) => panic!("invalid fixture turf"),
    };

    #[test]
    fn free_flight_does_not_apply_rolling_resistance() {
        let mut end = p(3.0, 0.0, 1.0);
        let mut vel = p(10.0, 0.0, -4.0);
        assert_eq!(
            TURF.resolve_sphere(p(2.0, 0.0, 1.1), &mut end, &mut vel, R, DT),
            Ok(None)
        );
        assert_eq!(end, p(3.0, 0.0, 1.0));
        assert_eq!(vel, p(10.0, 0.0, -4.0));
    }
    #[test]
    fn swept_impact_clamps_and_bounces() {
        let mut end = p(3.0, 0.0, -2.0);
        let mut vel = p(10.0, 0.0, -40.0);
        let hit = TURF
            .resolve_sphere(p(2.0, 0.0, 1.0), &mut end, &mut vel, R, DT)
            .unwrap()
            .unwrap();
        assert!(hit.bounced);
        assert!((hit.swept_time_fraction.unwrap() - (1.0 - R) / 3.0).abs() < 1e-6);
        assert_eq!(end, p(3.0, 0.0, R));
        assert_eq!(vel, p(10.0 - 1.3 * DT, 0.0, 40.0 * 0.56));
    }
    #[test]
    fn rolling_slows_without_reversal_and_upward_escape_is_clear() {
        let mut end = p(0.0, 0.0, R - 0.001);
        let mut vel = p(0.01, 0.0, -0.1);
        assert!(
            TURF.resolve_sphere(p(0.0, 0.0, R), &mut end, &mut vel, R, DT)
                .unwrap()
                .is_some()
        );
        assert_eq!(vel, Point3D::zero());
        end.z += 0.1;
        vel.z = 6.0;
        assert_eq!(
            TURF.resolve_sphere(p(0.0, 0.0, R), &mut end, &mut vel, R, DT),
            Ok(None)
        );
        assert_eq!(vel.z, 6.0);
    }
    #[test]
    fn rejects_bad_parameters_without_mutating_state() {
        assert!(HorizontalSurface::new(0.0, 1.1, 0.7, 1.3).is_err());
        assert!(HorizontalSurface::new(0.0, 0.56, 0.7, f32::NAN).is_err());
        let mut end = p(1.0, 2.0, 0.0);
        let mut vel = p(2.0, 1.0, -1.0);
        assert!(
            TURF.resolve_sphere(end, &mut end, &mut vel, R, -DT)
                .is_err()
        );
        assert_eq!(end, p(1.0, 2.0, 0.0));
        assert_eq!(vel, p(2.0, 1.0, -1.0));
    }
}

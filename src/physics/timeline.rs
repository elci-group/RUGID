//! Anti-parallelism: time is local to each affected body within a physics step.
use super::{CollisionEvent, PhysicsState, PhysicsSystem};
use crate::{cell::CellId, geometry3d::Point3D};
use std::collections::{BTreeMap, HashMap};
use std::time::Duration;

#[derive(Clone, Copy, Debug, PartialEq)]
pub enum Transition {
    /// Lock the current position and cancel velocity until released.
    Support,
    /// Remove support without modifying the body's mass.
    Release,
    /// Momentum change in kg m/s. Support absorbs impulses.
    Impulse(Point3D),
}

#[derive(Clone, Copy, Debug, PartialEq)]
pub struct TimedEvent {
    pub at: Duration,
    pub body: CellId,
    pub transition: Transition,
}

#[derive(Debug, PartialEq)]
pub enum TimingError {
    MissingBody,
    Immovable,
    InvalidImpulse,
    InvalidImpact,
    TimeOverflow,
}

#[derive(Default)]
pub(super) struct Timeline {
    now: Duration,
    pending: HashMap<CellId, BTreeMap<Duration, Vec<Transition>>>,
    last: Vec<TimedEvent>,
}

impl Timeline {
    pub(super) fn forget(&mut self, id: CellId) {
        self.pending.remove(&id);
    }
}

impl PhysicsSystem {
    pub fn elapsed(&self) -> Duration {
        self.timeline.now
    }

    /// Ordered by time, then body ID. Same-body ties retain submission order.
    pub fn last_events(&self) -> &[TimedEvent] {
        &self.timeline.last
    }

    /// Schedule relative to the current simulation boundary, including zero.
    pub fn schedule(
        &mut self,
        body: CellId,
        delay: Duration,
        transition: Transition,
    ) -> Result<Duration, TimingError> {
        let state = self.states.get(&body).ok_or(TimingError::MissingBody)?;
        if !state.mass.is_finite() || state.mass <= 0.0 {
            return Err(TimingError::Immovable);
        }
        if let Transition::Impulse(j) = transition {
            if ![j.x, j.y, j.z].iter().all(|v| (v / state.mass).is_finite()) {
                return Err(TimingError::InvalidImpulse);
            }
        }
        let at = self
            .elapsed()
            .checked_add(delay)
            .ok_or(TimingError::TimeOverflow)?;
        self.timeline
            .pending
            .entry(body)
            .or_default()
            .entry(at)
            .or_default()
            .push(transition);
        Ok(at)
    }

    /// The CCD sweep starts at the current clock. Travel time can cross steps.
    pub fn schedule_from_impact(
        &mut self,
        body: CellId,
        hit: &CollisionEvent,
        sweep: Duration,
        travel: Duration,
        transition: Transition,
    ) -> Result<Duration, TimingError> {
        if !(0.0..=1.0).contains(&hit.t) || sweep.is_zero() {
            return Err(TimingError::InvalidImpact);
        }
        let offset = Duration::try_from_secs_f64(sweep.as_secs_f64() * f64::from(hit.t))
            .map_err(|_| TimingError::TimeOverflow)?
            .min(sweep);
        self.schedule(
            body,
            offset
                .checked_add(travel)
                .ok_or(TimingError::TimeOverflow)?,
            transition,
        )
    }

    /// Advance each body only at its own discontinuities. End-boundary events
    /// are consumed here and contribute no motion until the following step.
    pub fn advance(&mut self, dt: Duration) -> Result<(), TimingError> {
        let start = self.timeline.now;
        let end = start.checked_add(dt).ok_or(TimingError::TimeOverflow)?;
        let Timeline { now, pending, last } = &mut self.timeline;
        last.clear();
        // The legacy states map permits direct removal between ticks.
        pending.retain(|id, _| self.states.contains_key(id));
        if dt.is_zero() {
            return Ok(());
        }
        for (&id, state) in &mut self.states {
            let mut cursor = start;
            if let Some(queue) = pending.get_mut(&id) {
                while queue.first_key_value().is_some_and(|(&at, _)| at <= end) {
                    let (at, actions) = queue.pop_first().unwrap();
                    integrate(state, self.gravity, at - cursor);
                    cursor = at;
                    for transition in actions {
                        match transition {
                            Transition::Support => {
                                state.is_static = true;
                                state.velocity = Point3D::new(0., 0., 0.);
                            }
                            Transition::Release if state.mass > 0. => state.is_static = false,
                            Transition::Impulse(j) if !state.is_static && state.mass > 0. => {
                                state.velocity += Point3D::new(
                                    j.x / state.mass,
                                    j.y / state.mass,
                                    j.z / state.mass,
                                );
                            }
                            _ => {}
                        }
                        last.push(TimedEvent {
                            at,
                            body: id,
                            transition,
                        });
                    }
                }
                if queue.is_empty() {
                    pending.remove(&id);
                }
            }
            integrate(state, self.gravity, end - cursor);
            state.acceleration = Point3D::new(0., 0., 0.);
        }
        last.sort_by_key(|e| (e.at, e.body));
        *now = end;
        Ok(())
    }
}

// Constant-acceleration integration keeps a split trajectory consistent with
// the unsplit one. Per-step forces remain active through all free segments.
fn integrate(state: &mut PhysicsState, gravity: Point3D, dt: Duration) {
    if state.is_static || dt.is_zero() {
        return;
    }
    let t = dt.as_secs_f32();
    let a = state.acceleration + gravity;
    state.position += state.velocity * t + a * (0.5 * t * t);
    state.velocity += a * t;
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::physics::{Collider, check_continuous_collision};
    use Transition::*;
    const A: CellId = CellId(1);
    const B: CellId = CellId(2);
    fn us(n: u64) -> Duration {
        Duration::from_micros(n)
    }
    fn x(v: f32) -> Point3D {
        Point3D::new(v, 0., 0.)
    }
    fn close(a: f32, b: f32) {
        assert!((a - b).abs() < 1e-7, "{a} != {b}");
    }

    #[test]
    fn impact_releases_two_sweets_one_microsecond_apart() {
        let mut p = PhysicsSystem::new();
        let hit = check_continuous_collision(
            x(2.),
            x(-2.),
            1.,
            &Collider::Plane {
                point: x(0.),
                normal: x(1.),
            },
        )
        .unwrap();
        for (id, delay) in [(B, 1), (A, 0)] {
            p.register(id, PhysicsState::new(2.));
            p.schedule(id, Duration::ZERO, Support).unwrap();
            for action in [Release, Impulse(x(4.))] {
                p.schedule_from_impact(id, &hit, us(16000), us(delay), action)
                    .unwrap();
            }
        }
        p.advance(us(16000)).unwrap();
        assert_eq!(
            p.last_events()
                .iter()
                .map(|e| (e.body, e.at))
                .collect::<Vec<_>>(),
            [
                (A, us(0)),
                (B, us(0)),
                (A, us(4000)),
                (A, us(4000)),
                (B, us(4001)),
                (B, us(4001))
            ]
        );
        close(p.states[&A].position.x, 0.024);
        close(p.states[&B].position.x, 0.023998);
        close(p.states[&A].position.y, 0.5 * 9.81 * 0.012 * 0.012);
        assert!(p.states[&A].position.y > p.states[&B].position.y);
    }

    #[test]
    fn boundary_and_later_release_fire_once() {
        let mut p = PhysicsSystem::new();
        p.register(A, PhysicsState::new(1.));
        p.schedule(A, us(20000), Release).unwrap();
        p.schedule(A, us(16000), Support).unwrap();
        p.advance(us(16000)).unwrap();
        assert!(p.states[&A].is_static);
        assert_eq!(p.get_deltas()[&A], p.states[&A].position);
        assert_eq!(p.last_events().len(), 1);
        p.advance(us(16000)).unwrap();
        assert_eq!(p.last_events().len(), 1);
        close(p.states[&A].velocity.y, 9.81 * 0.012);
        p.advance(us(1000)).unwrap();
        assert!(p.last_events().is_empty());
    }

    #[test]
    fn frame_partition_preserves_impulse_and_force() {
        fn run(steps: &[u64]) -> PhysicsState {
            let mut p = PhysicsSystem::new();
            p.register(A, PhysicsState::new(2.));
            p.schedule(A, us(9000), Impulse(x(2.))).unwrap();
            for &step in steps {
                p.states.get_mut(&A).unwrap().apply_force(x(4.));
                p.advance(us(step)).unwrap();
            }
            p.states.remove(&A).unwrap()
        }
        let a = run(&[16000]);
        let b = run(&[4000, 5000, 7000]);
        close(a.position.x, 0.007 + 0.016 * 0.016);
        close(a.position.x, b.position.x);
        close(a.position.y, b.position.y);
        close(a.velocity.x, b.velocity.x);
        assert_eq!(a.acceleration, x(0.));
    }

    #[test]
    fn invalid_input_and_reused_ids_do_not_move_bodies() {
        let mut p = PhysicsSystem::new();
        assert_eq!(p.schedule(A, us(0), Release), Err(TimingError::MissingBody));
        p.register(A, PhysicsState::new(0.));
        assert_eq!(p.schedule(A, us(0), Release), Err(TimingError::Immovable));
        p.register(A, PhysicsState::new(1.));
        assert_eq!(
            p.schedule(A, us(0), Impulse(x(f32::NAN))),
            Err(TimingError::InvalidImpulse)
        );
        p.schedule(A, us(1), Impulse(x(1.))).unwrap();
        p.register(A, PhysicsState::new(1.));
        p.tick(0.016);
        assert!(p.last_events().is_empty());
        close(p.states[&A].velocity.x, 0.);
        assert_eq!(p.advance(Duration::MAX), Err(TimingError::TimeOverflow));
    }
}

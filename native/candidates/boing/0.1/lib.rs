//! Safe, allocation-free suspension tick. Call from the physics clock.
macro_rules! record {
    ($name:ident { $($field:ident : $ty:ty),* $(,)? }) => {
        #[repr(C)]
        #[derive(Clone, Copy, Debug, Default)]
        pub struct $name { $(pub $field: $ty),* }
    }
}
record!(Curve { scale:f64, half:f64, full:f64, twice:f64 });
record!(Corner {
    spring:Curve, compression:Curve, rebound:Curve, tyre:Curve,
    mass:f64, ratio:f64, bump:f64, droop:f64, stop:f64, heat_capacity:f64, cooling:f64
});
record!(Setup {
    mass:f64, pitch_inertia:f64, roll_inertia:f64, height:f64,
    front:f64, rear:f64, track:[f64;2], bar:[f64;2], wheel:[Corner;4]
});
record!(State { q:[f64;7], v:[f64;7], heat:[f64;4] });
record!(Input { road:[f64;4], ax:f64, ay:f64, payload:f64, health:[f64;4] });
record!(Output {
    normal:[f64;4], travel:[f64;4], support:[f64;4], power:[f64;4], acceleration:[f64;7]
});
#[repr(u32)]
pub enum Profile { Comfort, Sport, Van, Offroad, Bus, Track }
unsafe extern "C" {
    fn boing_preset(id:u32, cfg:*mut Setup) -> i32;
    fn boing_step(cfg:*const Setup, x:*mut State, a:*const Input, b:*const Input,
                  dt:f64, out:*mut Output) -> i32;
}
impl Input {
    pub fn flat() -> Self { Self { health:[1.;4], ..Self::default() } }
}
impl Setup {
    pub fn preset(id:Profile) -> Self {
        let mut s=Self::default();
        // SAFETY: live writable repr(C) value, no pointer retained.
        assert_eq!(unsafe {boing_preset(id as u32,&mut s)},1);
        s
    }
    pub fn step(&self,x:&mut State,a:&Input,b:&Input,dt:f64) -> Option<Output> {
        let mut out=Output::default();
        // SAFETY: exclusive mutable borrows, matching C layouts and synchronous call.
        let ok=unsafe {boing_step(self,x,a,b,dt,&mut out)};
        (ok==1).then_some(out)
    }
}
#[test]
fn rest() {
    assert_eq!(std::mem::size_of::<State>(),144);
    let mut x=State::default();
    let a=Input::flat();
    let s=Setup::preset(Profile::Comfort);
    let o=s.step(&mut x,&a,&a,1./240.).unwrap();
    assert!(o.normal.iter().all(|n| *n>0.));
    assert!(x.q[0].abs()<1e-10);
    assert!(s.step(&mut x,&a,&a,f64::NAN).is_none());
}

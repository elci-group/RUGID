pub const ZONES:usize=6;
#[repr(C)] #[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct Crumple{pub energy:[f32;ZONES],pub revision:[u32;ZONES]}
#[repr(C)] #[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct Change{pub applied:u32,pub zone:u32,pub revision:u32,pub crush:f32}
#[repr(C)] #[derive(Clone,Copy)]
pub struct Hit{pub point_x:f32,pub outward:[f32;3],pub impulse_ns:f32,pub closing_mps:f32,
 pub reduced_mass_kg:f32,pub restitution:f32,pub share:f32}
const YIELD:[f32;ZONES]=[350.,350.,310.,310.,260.,260.];
const CAP:[f32;ZONES]=[28000.,28000.,24000.,24000.,16000.,16000.];
const DEPTH:[f32;ZONES]=[0.42,0.42,0.37,0.37,0.26,0.26];
fn zone(h:Hit)->Option<usize>{
 let [x,y,z]=h.outward;
 if ![x,y,z,h.point_x].iter().all(|v|v.is_finite()){return None;}
 let norm=x*x+y*y+z*z;
 if !(0.81..=1.21).contains(&norm)||y.abs()>x.abs().max(z.abs()){return None;}
 let side=(h.point_x>=0.) as usize;
 Some(if z.abs()>=x.abs(){if z>=0.{side}else{2+side}}else{4+(x>=0.) as usize})
}
impl Crumple{
 pub fn apply(&mut self,h:Hit)->Change{
  let Some(i)=zone(h)else{return Change::default();};
  let [j,v,m,e,s]=[h.impulse_ns,h.closing_mps,h.reduced_mass_kg,h.restitution,h.share].map(|x|x as f64);
  if ![j,v,m,e,s].iter().all(|x|x.is_finite())||j<=0.||v<=0.||m<=0.||!(0. ..=1.).contains(&e)||!(0. ..=1.).contains(&s){return Change::default();}
  // Normal contact work and a reduced-mass energy cap. No momentum is
  // re-applied here; this is a bounded plastic-response tuning model.
  let work=(j*v-j*j/(2.*m)).max(0.).min(0.5*m*v*v*(1.-e*e))*s;
  let old=self.energy[i];
  if !old.is_finite()||!(0. ..=CAP[i]).contains(&old){return Change::default();}
  let new=(f64::from(old)+(work-f64::from(YIELD[i])).max(0.)).min(f64::from(CAP[i])) as f32;
  if new<=old{return Change::default();}
  self.energy[i]=new;self.revision[i]=self.revision[i].wrapping_add(1);
  Change{applied:1,zone:i as u32,revision:self.revision[i],crush:(new/CAP[i]).sqrt()}
 }
 pub fn depth_m(&self,zone:usize)->Option<f32>{Some((*self.energy.get(zone)?/CAP[zone]).sqrt()*DEPTH[zone])}
}
/// Safety: state must be an exclusive pointer to a live writable Crumple.
#[no_mangle] pub unsafe extern "C" fn rugid_crumple_v1(state:*mut Crumple,h:Hit)->Change{
 match unsafe{state.as_mut()}{Some(s)=>s.apply(h),None=>Change::default()}
}
#[cfg(test)]mod tests{
 use super::*;
 fn hit(x:f32,v:f32)->Hit{Hit{point_x:x,outward:[0.,0.,1.],impulse_ns:104.*v,
 closing_mps:v,reduced_mass_kg:100.,restitution:0.04,share:1.}}
 #[test] fn low(){assert_eq!(Crumple::default().apply(hit(-0.5,1.)),Change::default());}
 #[test] fn mirrored_isolated(){let mut a=Crumple::default();let mut b=a;let l=a.apply(hit(-0.5,10.));let r=b.apply(hit(0.5,10.));assert_eq!((l.zone,r.zone),(0,1));assert_eq!(l.crush,r.crush);assert_eq!(a.energy[1..],[0.;5]);assert_eq!(b.energy[0],0.);assert_eq!(a.revision,[1,0,0,0,0,0]);}
 #[test] fn saturated(){let mut a=Crumple::default();assert_eq!(a.apply(hit(-0.5,100.)).crush,1.);assert_eq!(a.energy[0],CAP[0]);assert_eq!(a.apply(hit(-0.5,100.)),Change::default());assert_eq!(a.depth_m(0),Some(0.42));}
 #[test] fn invalid(){let mut a=Crumple::default();let mut h=hit(-0.5,10.);h.impulse_ns=f32::NAN;assert_eq!(a.apply(h),Change::default());h=hit(-0.5,10.);h.outward=[0.,1.,0.];assert_eq!(a.apply(h),Change::default());}
 #[test] fn energy_clipped(){let mut a=Crumple::default();let mut h=hit(-0.5,10.);h.impulse_ns=20.;assert_eq!(a.apply(h),Change::default());h.impulse_ns=1500.;h.restitution=1.;assert_eq!(a.apply(h),Change::default());h.restitution=0.04;h.share=0.4;
 assert!(a.apply(h).applied==1&&a.energy[0]<2000.);}
}

// RUGID assembly proof. SI contact energy at boundary, N/mm and mm inside
// cohesive mounts. Deterministic fixed topology, no heap allocation per solve.
pub const PARTS:usize=11;
pub const LINKS:usize=17;
type Vec3=[f32;3];
const fn v(x:f32,y:f32,z:f32)->Vec3{[x,y,z]}
fn sub(a:Vec3,b:Vec3)->Vec3{[a[0]-b[0],a[1]-b[1],a[2]-b[2]]}
fn add(a:Vec3,b:Vec3)->Vec3{[a[0]+b[0],a[1]+b[1],a[2]+b[2]]}
fn mul(a:Vec3,s:f32)->Vec3{[a[0]*s,a[1]*s,a[2]*s]}
fn dot(a:Vec3,b:Vec3)->f32{a[0]*b[0]+a[1]*b[1]+a[2]*b[2]}
fn cross(a:Vec3,b:Vec3)->Vec3{v(a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0])}
fn finite(a:Vec3,max:f32)->bool{a.iter().all(|x|x.is_finite()&&x.abs()<=max)}
#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct Mounts{pub damage:[f32;LINKS],pub broken:u32,pub detached:u32,pub revision:u32,pub cracked:u32}
#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct MountChange{pub broken:u32,pub detached:u32,pub revision:u32,pub cracked:u32,pub used_j:f32,pub maximum_n_per_mm:f32}
#[derive(Clone,Copy,Default)]
struct Pose{offset:Vec3,rotation:Vec3}
#[derive(Clone,Copy)]
struct Material {opening:f32,shear:f32,k_open:f32,k_slide:f32,g_open:f32,g_slide:f32,travel_mm:f32}
struct Surface{part:u8,bond:u8,limit:f32,gc:f32,area:f32}
include!("vehicle_fragility_cooked.rs");
#[derive(Clone,Copy)]
struct Link{a:u8,b:u8,anchor:Vec3,normal:Vec3,len:f32,width:f32,mat:u8}
const X:Vec3=v(1.,0.,0.);
const NX:Vec3=v(-1.,0.,0.);
const Y:Vec3=v(0.,1.,0.);
const Z:Vec3=v(0.,0.,1.);
const fn seam(a:u8,b:u8,p:Vec3,n:Vec3,len:f32,width:f32,mat:u8)->Link{Link{a,b,anchor:p,normal:n,len,width,mat}}
const GRAPH:[Link;LINKS]=[
 seam(0,1,v(-0.58,0.50,0.84),Z,360.,22.,0), seam(0,1,v(0.58,0.50,0.84),Z,360.,22.,0),
 seam(1,2,v(-0.64,0.41,0.91),Z,180.,12.,1), seam(1,2,v(0.64,0.41,0.91),Z,180.,12.,1),
 seam(0,3,v(-0.51,0.99,0.49),Y,185.,16.,3), seam(0,3,v(0.51,0.99,0.49),Y,185.,16.,3), seam(1,3,v(0.,0.87,0.86),Y,115.,15.,3),
 seam(0,4,v(-0.88,0.70,0.62),NX,245.,16.,3), seam(0,5,v(0.88,0.70,0.62),X,245.,16.,3),
 seam(1,6,v(-0.70,0.68,0.85),Z,130.,11.,1), seam(4,6,v(-0.89,0.70,0.81),NX,100.,11.,1),
 seam(1,7,v(0.70,0.68,0.85),Z,130.,11.,1), seam(5,7,v(0.89,0.70,0.81),X,100.,11.,1),
 seam(0,8,v(-0.63,1.10,0.23),Y,410.,16.,2), seam(0,8,v(0.63,1.10,0.23),Y,410.,16.,2),
 seam(0,9,v(0.,0.50,-0.87),Z,720.,22.,0),
 seam(9,10,v(0.,0.43,-0.91),Z,650.,14.,1),
];
const CENTRES:[Vec3;PARTS]=[v(0.,0.58,0.),v(0.,0.52,0.82),v(0.,0.42,0.94),v(0.,1.,0.67),v(-0.85,0.72,0.62),v(0.85,0.72,0.62),v(-0.74,0.68,0.85),v(0.74,0.68,0.85),v(0.,1.14,0.25),v(0.,0.52,-0.85),v(0.,0.43,-0.94)];
const USED:usize=LINKS;
fn edge(i:usize)->Link{GRAPH[i]}
#[repr(C)]
#[derive(Clone,Copy)]
pub struct Impact{pub x:f32,pub z:f32,pub half_width:f32,pub half_length:f32,pub depth:f32,pub work_j:f32,pub zone:u32}
fn mounted_pose(part:usize,pose:Pose,anchor:Vec3,dimensions:Vec3)->Vec3{
 let c=CENTRES[part];
 let delta=v((anchor[0]-c[0])*dimensions[0],anchor[1]-c[1],(anchor[2]-c[2])*dimensions[2]);
 // Rodrigues: orientation and translation are evaluated before subtracting
 // the two mount sites; pure common-mode motion does not break a joint.
 let theta=dot(pose.rotation,pose.rotation).sqrt();
 let d=if theta<1.0e-6 {cross(pose.rotation,delta)} else{
   let n=mul(pose.rotation,1./theta);
   add(add(mul(delta,theta.cos()-1.),mul(cross(n,delta),theta.sin())),mul(n,dot(n,delta)*(1.-theta.cos())))
 };
 add(pose.offset,d)
}
fn support(broken:u32)->u32{
 let mut known=1u32;
 for _ in 0..PARTS {let before=known;for i in 0..USED{
   if broken&(1<<i)!=0{continue}let e=edge(i);let ends=(1<<e.a)|(1<<e.b);
   // Only an authored carrier can support its dependent part. A lamp
   // may survive on its fender, but cannot hold the radiator carrier.
   if known&(1<<e.a)!=0 {known|=ends;}
 }if known==before{break}}
 ((1<<PARTS)-1)&!known
}
impl Mounts{
 fn evaluate(&mut self,poses:&[Pose;PARTS],dims:Vec3,budget:f32)->MountChange{
  if !finite(dims,8.)||dims[0]<=0.||dims[2]<=0.||!budget.is_finite()||budget<=0.||budget>1.0e6
  ||poses.iter().any(|p|!finite(p.offset,3.)||!finite(p.rotation,1.5))||
     self.damage.iter().any(|x|!x.is_finite()||*x<0.||*x>1.)
     || self.broken>>USED!=0||self.detached!=support(self.broken){return MountChange::default();}
  let old=*self;let mut best=[(0f32,0f32,0f32);USED];let mut highest: f32=0.;let mut surface_q=[0f32;2];
  for (i,slot) in best.iter_mut().enumerate(){
   let e=edge(i);
   if self.broken&(1<<i)!=0||self.detached&((1<<e.a)|(1<<e.b))!=0{continue}
   let delta=mul(sub(mounted_pose(e.b as usize,poses[e.b as usize],e.anchor,dims),mounted_pose(e.a as usize,poses[e.a as usize],e.anchor,dims)),1000.);
   let resolved=dot(delta,e.normal);
   let open=resolved.max(0.);
   let slip=dot(sub(delta,mul(e.normal,resolved)),sub(delta,mul(e.normal,resolved))).sqrt();
   let m=MAT[e.mat as usize];
   let (qn,qt)=(m.k_open*open,m.k_slide*slip);
   highest=highest.max(qn.hypot(qt));
   for (ix,surface) in SURFACES.iter().enumerate(){
    if surface.bond==e.mat&&(surface.part==e.a||surface.part==e.b) {surface_q[ix]=surface_q[ix].max(qn.hypot(qt));}
   }
   let specific=(qn/m.opening).hypot(qt/m.shear);
   let travel=open.hypot(slip);
   if specific<1.&&travel<m.travel_mm{continue}
   // Initiation = mixed line load; evolution = separate opening/shear
   // fracture work over a finite bonded area, glass bond is not glass bulk.
   let mix=qt*qt/(qn*qn+qt*qt).max(1.0e-8);
   let toughness=m.g_open+(m.g_slide-m.g_open)*mix*mix;
   let fracture=toughness*e.width*e.len*0.001;
   let mut requested=((specific-1.).max(0.)*0.7).min(1.);
   if travel>=m.travel_mm{requested=1.}
   *slot=(specific.max(travel/m.travel_mm),fracture,requested);
  }
  let mut remain=budget;
  for _ in 0..USED{
   let mut i=0;for k in 1..USED{if best[k].0>best[i].0{i=k}}
   let (ratio,fracture,fraction)=best[i];best[i]=(0.,0.,0.);
   if ratio<=0.||remain<=0.{break}
   let previous=&mut self.damage[i];
   let wanted=(fraction-*previous).max(0.);
   let gain=(remain/fracture).min(wanted);
   if gain<=0.{continue}
   let damage=(*previous+gain).min(1.);
   remain=(remain-(damage-*previous)*fracture).max(0.);
   *previous=damage;
   if damage>=1.-1.0e-6{self.broken|=1<<i;}
  }
  self.detached=support(self.broken);
  // Surface fracture marks are independent of the mounting seam. These are
  // explicitly fictional co-located reaction caps for the two study pieces.
  // Laminate can crack while it remains carried by intact adhesive seams.
  for (i,s) in SURFACES.iter().enumerate(){
    let mask=1u32<<s.part;let energy=s.gc*s.area*0.001;
    if self.cracked&mask==0&&surface_q[i]>=s.limit&&remain>=energy{self.cracked|=mask;remain-=energy;}
  }
  if *self!=old {self.revision=self.revision.saturating_add(1)}
  MountChange{broken:self.broken,detached:self.detached,revision:self.revision,cracked:self.cracked,used_j:(budget-remain).max(0.).min(budget),maximum_n_per_mm:highest}
 }
}
fn impact_poses(i:Impact)->[Pose;PARTS]{
 let mut poses=[Pose::default();PARTS];
 let nx=(i.x/i.half_width).clamp(-1.1,1.1);
 let nz=(i.z/i.half_length).clamp(-1.1,1.1);
 for k in 1..PARTS{
  let c=CENTRES[k];let side=if i.zone%2==0{-1.}else{1.};
  let rear=i.zone>=2&&i.zone<4;
  let end=if rear{-1.}else{1.};
  let local=if i.zone<4{((c[2]*end-0.20)/0.73).clamp(0.,1.)}else{((side*c[0]-0.25)/0.60).clamp(0.,1.)};
  let dist=(c[0]-nx).abs()*0.68+(c[2]-nz).abs()*0.42;
  let q=local*(1.-dist).clamp(0.,1.)*i.depth;
  let rigidity=match k{1|9=>0.38,2|10=>0.94,3=>0.67,4|5=>0.52,6|7=>0.86,_=>0.12};
  poses[k]=Pose{offset:if i.zone<4{v(-nx*q*0.26,q*0.17,-end*q*rigidity)}else{v(-side*q*rigidity,q*0.2,q*0.13)},
    rotation:v(q*0.65,q*side*1.1,q*0.72*side)};
 }
 poses
}
/// Safety: state points at live exclusive writable storage matching the C ABI.
#[no_mangle] pub unsafe extern "C" fn rugid_vehicle_mounts_v1(state:*mut Mounts,i:Impact)->MountChange{
 let Some(a)=(unsafe{state.as_mut()})else{return MountChange::default()};
 if ![i.x,i.z,i.half_width,i.half_length,i.depth,i.work_j].iter().all(|x|x.is_finite())||
  !(0.45..=3.).contains(&i.half_width)||!(1.2..=5.).contains(&i.half_length)||!(0. ..=0.50).contains(&i.depth)||i.zone>=6{return MountChange::default();}
 a.evaluate(&impact_poses(i),v(i.half_width,1.,i.half_length),i.work_j)
}

#[cfg(test)]
mod tests{
 use super::*;
 const DIMS:Vec3=[0.93,1.,2.45];
 fn adjust(k:usize,delta:Vec3)->[Pose;PARTS]{
  let mut p=[Pose::default();PARTS];p[k].offset=delta;p
 }
 #[test]fn abi(){assert_eq!(std::mem::size_of::<Mounts>(),84);assert_eq!(std::mem::size_of::<Impact>(),28);assert_eq!(std::mem::size_of::<MountChange>(),24);}
 #[test]fn shared_translate_is_invariant(){
  let mut m=Mounts::default();let p=[Pose{offset:[0.9,0.2,-0.4],rotation:[0.;3]};PARTS];
  assert_eq!(m.evaluate(&p,DIMS,150.),MountChange::default());
 }
 #[test]fn shared_rigid_yaw_is_invariant(){
  let mut m=Mounts::default();let rot=0.31_f32;
  let p=std::array::from_fn(|k|{
   let c=CENTRES[k];let (x,z)=(c[0]*DIMS[0],c[2]*DIMS[2]);
   Pose{offset:[(rot.cos()-1.)*x+rot.sin()*z,0.,-rot.sin()*x+(rot.cos()-1.)*z],rotation:[0.,rot,0.]}
  });
  let r=m.evaluate(&p,DIMS,300.);assert_eq!(r.revision,0);assert!(r.maximum_n_per_mm<0.01,r#"{r:?}"#);
 }
 #[test]fn alternative_paths_hold_and_subassembly_loses_both(){
  let front=(1<<1)|(1<<2)|(1<<6)|(1<<7);
  assert_eq!(support(1),0); // second chassis flange and several indirect load paths
  assert_eq!(support((1<<2)|(1<<3)),1<<2); // last bumper support only
  assert_eq!(support((1<<0)|(1<<1)),(1<<1)|(1<<2));
  assert_eq!(support((1<<0)|(1<<1)|(1<<10)|(1<<12)),front);
  assert_eq!(support(1<<15),(1<<9)|(1<<10));
 }
 #[test]fn open_bonnet_does_not_break_aligned_hinges_after_latch_release(){
  let mut m=Mounts::default();m.broken=1<<6;m.detached=support(m.broken);
  let t=0.35_f32;
  let y=0.99-CENTRES[3][1];let z=(0.49-CENTRES[3][2])*DIMS[2];
  let offset=[0.,(1.-t.cos())*y+t.sin()*z,-t.sin()*y+(1.-t.cos())*z];
  let mut p=[Pose::default();PARTS];p[3]=Pose{offset,rotation:[t,0.,0.]};
  let r=m.evaluate(&p,DIMS,100.);
  assert_eq!(r.broken,1<<6);assert_eq!(r.detached,0);assert!(r.maximum_n_per_mm<0.01);
 }
 #[test]fn mirrored_and_deterministic(){
  let mut left=Mounts::default();let mut right=Mounts::default();
  let a=Impact{x:-0.5,z:2.1,half_width:0.93,half_length:2.45,depth:0.22,work_j:90.,zone:0};
  let b=Impact{x:0.5,zone:1,..a};
  let x=unsafe{rugid_vehicle_mounts_v1(&mut left,a)};let y=unsafe{rugid_vehicle_mounts_v1(&mut right,b)};
  assert!((x.maximum_n_per_mm-y.maximum_n_per_mm).abs()<0.01);
  assert!((x.used_j-y.used_j).abs()<0.01);
  assert_eq!(x.detached.count_ones(),y.detached.count_ones());
  assert_eq!(unsafe{rugid_vehicle_mounts_v1(&mut Mounts::default(),a)},x);
 }
 #[test]fn pure_compression_does_not_peel_bumper(){
  let mut a=Mounts::default();let r=a.evaluate(&adjust(2,[0.,0.,-0.12]),DIMS,400.);
  assert_eq!(r.broken,0);assert_eq!(r.maximum_n_per_mm,0.);
 }
 #[test]fn main_branches_and_budget(){
  let p=adjust(2,[0.,0.055,0.025]);
  let mut m=Mounts::default();
  let a=m.evaluate(&p,DIMS,1.);assert!(a.used_j<=1.&&a.used_j>0.);assert_eq!(a.broken,0);
  let b=m.evaluate(&p,DIMS,90.);assert_eq!(b.broken&12,12);assert_eq!(b.detached,1<<2);
  let held=m;let c=m.evaluate(&[Pose::default();PARTS],DIMS,90.);
  assert_eq!(m,held);assert_eq!(c.used_j,0.);assert_eq!(c.detached,b.detached);
 }
 #[test]fn glazing_cracks_separately_from_adhesive(){
  let mut m=Mounts::default();let r=m.evaluate(&adjust(8,[0.,0.0028,0.]),DIMS,100.);
  assert_eq!(r.cracked,1<<8);assert_eq!(r.broken,0);assert_eq!(r.detached,0);
 }
 #[test]fn unchanged_peak_cannot_add_work_twice(){
  let p=adjust(2,[0.,0.0064,0.]);
  let mut m=Mounts::default();let a=m.evaluate(&p,DIMS,100.);let b=m.evaluate(&p,DIMS,100.);
  assert!(a.used_j>0.);assert_eq!(b.used_j,0.);assert_eq!(a.revision,b.revision);
 }
 #[test]fn invalid_is_immutable(){
  let mut m=Mounts::default();let r=m.evaluate(&adjust(3,[0.,f32::NAN,0.]),DIMS,20.);
  assert_eq!(m,Mounts::default());assert_eq!(r,MountChange::default());
 }
}

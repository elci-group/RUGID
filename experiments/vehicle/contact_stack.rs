// RUGID physical TexMat: an energy-budgeted unilateral crush contact path.
// Contact proxies are AABBs in stable car-local coordinates, in mm.
// Current solver is coaxial along the dominant collision normal; no FEM.
pub const MAX_PARTS:usize=48;
const EPS:f64=1e-7;
#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct Law {
 pub density_kg_m3:f64,pub thickness_mm:f64,
 // Geometry-dependent assembly coefficients, not bulk Young's modulus.
 pub stiffness_n_mm:f64,pub yield_n:f64,pub hardening_n_mm:f64,pub stroke_mm:f64
}
impl Law{
 fn valid(self)->bool{
  [self.density_kg_m3,self.thickness_mm,self.stiffness_n_mm,self.yield_n,self.hardening_n_mm,self.stroke_mm].iter().all(|x|x.is_finite()&&*x>=0.)
  &&self.density_kg_m3>0.&&self.thickness_mm>0.&&self.stiffness_n_mm>0.&&self.yield_n>0.&&
  self.stroke_mm<=1500.&&self.thickness_mm<=1500.
 }
 fn work(self,x:f64)->f64{
  let t=(self.yield_n/self.stiffness_n_mm).min(x);
  let p=x-t;
  (0.5*self.stiffness_n_mm*t*t+self.yield_n*p+0.5*self.hardening_n_mm*p*p)*0.001
 }
 fn force(self,x:f64)->f64{
  let y=self.yield_n/self.stiffness_n_mm;
  if x<=y{self.stiffness_n_mm*x}else{self.yield_n+self.hardening_n_mm*(x-y)}
 }
 fn plastic(self,x:f64)->f64{(x-self.force(x)/self.stiffness_n_mm).max(0.)}
}
#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct Element{
 pub id:u32,pub law_id:u32,pub min_mm:[f64;3],pub max_mm:[f64;3],
 pub enabled:u32,pub reserved:u32,
}
#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct Input{
 pub front_id:u32,pub axis:u32,pub direction:i32,pub reserved:u32,
 pub max_request_mm:f64,pub work_budget_j:f64,
}
#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct Patch{
 pub id:u32,pub parent:u32,pub active:u32,pub reserved:u32,
 pub displacement_mm:f64,pub residual_mm:f64,pub reaction_n:f64,pub transmitted_n:f64,
 pub local_work_j:f64,pub first_touch_mm:f64,pub support_load_n:f64,
}
#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct ResultHead{
 pub valid:u32,pub count:u32,pub first_stop_id:u32,pub stopped:u32,
 pub travel_mm:f64,pub spent_j:f64,pub unresolved_j:f64,pub reaction_n:f64,
}
pub fn resolve(elements:&[Element],laws:&[Law],h:Input,patches:&mut [Patch])->ResultHead{
 let bad=ResultHead::default();
 if elements.is_empty()||elements.len()>MAX_PARTS||laws.is_empty()||laws.len()>MAX_PARTS||
    h.axis>2||![-1,1].contains(&h.direction)||h.reserved!=0||
    !h.work_budget_j.is_finite()||!(0. ..=5_000_000.).contains(&h.work_budget_j)||
    !h.max_request_mm.is_finite()||!(0. ..=1500.).contains(&h.max_request_mm){return bad}
 let n=elements.len();let axis=h.axis as usize;let d=h.direction as f64;
 let mut order=[0usize;MAX_PARTS];let mut back=[0f64;MAX_PARTS];let mut front=[0f64;MAX_PARTS];
 for (i,b) in elements.iter().enumerate(){
  if b.id==0||b.reserved!=0||b.enabled>1||elements[..i].iter().any(|a|a.id==b.id)||
   laws.get(b.law_id as usize).filter(|a|a.valid()).is_none()||
   (0..3).any(|j|!b.min_mm[j].is_finite()||!b.max_mm[j].is_finite()||b.min_mm[j]>=b.max_mm[j]||
       b.min_mm[j].abs()>10_000.||b.max_mm[j].abs()>10_000.){return bad}
  order[i]=i;
  let (a,b)=(b.min_mm[axis]*d,b.max_mm[axis]*d);
  back[i]=a.min(b);front[i]=a.max(b);
 }
 let Some(root)=elements.iter().position(|x|x.enabled==1&&x.id==h.front_id)else{return bad};
 order[..n].sort_unstable_by(|&i,&j|back[i].total_cmp(&back[j]).then(elements[i].id.cmp(&elements[j].id)));
 let overlaps=|i:usize,j:usize|(0..3).filter(|x|*x!=axis).all(|a|
   elements[i].max_mm[a].min(elements[j].max_mm[a])-elements[i].min_mm[a].max(elements[j].min_mm[a])>0.05);
 // One contact path per receiver, canonical chosen for ties. Branches
 // sum equal-and-opposite forces; geometric offsets still constrain all
 // candidate contact pairs via shortest paths of non-negative gaps.
 let mut arrival=[f64::INFINITY;MAX_PARTS];let mut parent=[usize::MAX;MAX_PARTS];arrival[root]=0.;
 for (u,&i) in order[..n].iter().enumerate(){
  if !arrival[i].is_finite()||arrival[i]>h.max_request_mm{continue}
  for &j in &order[u+1..n]{
   if elements[j].enabled!=1||!overlaps(i,j){continue}
   if front[i]>back[j]+EPS {
    // Fail closed for overlapping eligible stop hulls; do not treat
    // a pre-existing overlap as a valid on-contact, freestanding path.
    return bad;
   }
   let touch=arrival[i]+(back[j]-front[i]).max(0.);
   if touch<arrival[j]-EPS||((touch-arrival[j]).abs()<=EPS&&parent[j]!=usize::MAX&&elements[i].id<elements[parent[j]].id){
    arrival[j]=touch;parent[j]=i;
   }
  }
 }
 let law=|i:usize|laws[elements[i].law_id as usize];
 let mut limit=h.max_request_mm;
 let mut stop=0;
 for i in 0..n{
  let cap=arrival[i]+law(i).stroke_mm;
  if cap<limit-EPS||(cap.is_finite()&&(cap-limit).abs()<=EPS&&(stop==0||elements[i].id<stop)){
   limit=cap;stop=elements[i].id;
  }
 }
 let work=|q:f64|order[..n].iter().map(|&i|law(i).work((q-arrival[i]).max(0.))).sum::<f64>();
 let mut q=limit;
 if h.work_budget_j<=0.{q=0.;}
 else if work(limit)>h.work_budget_j{
  let (mut lo,mut hi)=(0.,limit);
  for _ in 0..56{let mid=(lo+hi)*0.5;if work(mid)<=h.work_budget_j{lo=mid}else{hi=mid}}
  q=lo;
 }
 let physical_stop=stop!=0&&(q-limit).abs()<=EPS&&h.work_budget_j>0.;
 let mut transmit=[0f64;MAX_PARTS];let mut support=[0f64;MAX_PARTS];let mut active=[false;MAX_PARTS];
 for i in 0..n{
  let x=(q-arrival[i]).max(0.);
  active[i]=(i==root&&q>0.)||(parent[i]!=usize::MAX&&q+EPS>=arrival[i]&&q>0.);
  support[i]=law(i).force(x);
  transmit[i]=support[i];
 }
 for &i in order[..n].iter().rev(){
  if active[i]&&parent[i]!=usize::MAX{transmit[parent[i]]+=transmit[i];}
 }
 let count=active[..n].iter().filter(|v|**v).count();
 if patches.len()<count{return bad}
 let mut at=0;
 for &i in &order[..n]{
  if !active[i]{continue}
  let l=law(i);let x=(q-arrival[i]).max(0.);
  patches[at]=Patch{id:elements[i].id,parent:if i==root{0}else{elements[parent[i]].id},active:1,reserved:0,
   displacement_mm:x,residual_mm:l.plastic(x),reaction_n:transmit[i],transmitted_n:transmit[i]-support[i],
   local_work_j:l.work(x),first_touch_mm:arrival[i],support_load_n:support[i]};
  at+=1;
 }
 let spent=work(q);
 ResultHead{valid:1,count:count as u32,first_stop_id:if physical_stop{stop}else{0},stopped:u32::from(physical_stop),
  travel_mm:q,spent_j:spent,unresolved_j:(h.work_budget_j-spent).max(0.),reaction_n:transmit[root]}
}
// SAFETY: valid, aligned nonaliasing input/output memory for the supplied lengths.
#[no_mangle]
pub unsafe extern "C" fn rugid_texmat_contact_stack_v1(
 p:*const Element,n:usize,m:*const Law,k:usize,hit:Input,out:*mut Patch,cap:usize)->ResultHead{
 if p.is_null()||m.is_null()||out.is_null()||n>MAX_PARTS||k>MAX_PARTS||cap>MAX_PARTS||n==0||k==0{return ResultHead::default()}
 resolve(unsafe{std::slice::from_raw_parts(p,n)},unsafe{std::slice::from_raw_parts(m,k)},hit,unsafe{std::slice::from_raw_parts_mut(out,cap)})
}
#[cfg(test)]
mod tests{
 use super::*;
 const A:Law=Law{density_kg_m3:7850.,thickness_mm:0.9,stiffness_n_mm:120.,yield_n:2400.,hardening_n_mm:45.,stroke_mm:180.};
 const B:Law=Law{density_kg_m3:2700.,thickness_mm:1.8,stiffness_n_mm:650.,yield_n:6500.,hardening_n_mm:115.,stroke_mm:62.};
 const STOP:Law=Law{density_kg_m3:7100.,thickness_mm:12.,stiffness_n_mm:4500.,yield_n:34000.,hardening_n_mm:2000.,stroke_mm:0.};
 fn e(id:u32,l:u32,x:f64,z:f64)->Element{Element{id,law_id:l,min_mm:[x,0.,z],max_mm:[x+120.,100.,z+20.],enabled:1,reserved:0}}
 const I:Input=Input{front_id:1,axis:2,direction:1,reserved:0,max_request_mm:180.,work_budget_j:900.};
 fn bend(es:&[Element],i:Input)->(ResultHead,[Patch;MAX_PARTS]){let mut p=[Patch::default();MAX_PARTS];(resolve(es,&[A,B,STOP],i,&mut p),p)}
 #[test]fn all_sequential_components_touch_and_stop(){
  let (r,p)=bend(&[e(1,0,0.,0.),e(2,1,0.,50.),e(3,2,0.,100.)],I);
  assert_eq!((r.valid,r.count,r.first_stop_id,r.stopped),(1,3,3,1));
  assert_eq!([p[0].displacement_mm,p[1].displacement_mm,p[2].displacement_mm],[60.,30.,0.]);
  assert!(p[0].transmitted_n>0.&&p[1].residual_mm>0.);
  assert!((p[0].reaction_n-p[0].support_load_n-p[1].reaction_n).abs()<EPS);
  assert!((r.spent_j+r.unresolved_j-I.work_budget_j).abs()<EPS);
 }
 #[test]fn metal_stop_reduces_fold_with_same_work(){
  let (r,_)=bend(&[e(1,0,0.,0.),e(2,2,0.,50.)],I);
  let (free,_)=bend(&[e(1,0,0.,0.)],I);
  assert_eq!(r.travel_mm,30.);assert!(free.travel_mm>r.travel_mm*3.);
 }
 #[test]fn lateral_miss_no_force_to_nonintersecting_part(){
  let (a,_)=bend(&[e(1,0,0.,0.)],I);let (b,_)=bend(&[e(1,0,0.,0.),e(2,2,121.,50.)],I);
  assert_eq!(a,b)
 }
 #[test]fn low_work_never_activates_receiver(){
  let h=Input{work_budget_j:2.,..I};let (r,p)=bend(&[e(1,0,0.,0.),e(2,2,0.,50.)],h);
  assert_eq!(r.count,1);assert!(r.travel_mm<30.&&r.unresolved_j<EPS&&p[0].transmitted_n==0.);
 }
 #[test]fn reversed_and_permuted_are_exact(){
  let a=[e(1,0,0.,0.),e(2,1,0.,50.),e(3,2,0.,100.)];
  let c=[a[2],a[0],a[1]].map(|mut p|{let f=p.min_mm[2];p.min_mm[2]=-p.max_mm[2];p.max_mm[2]=-f;p});
  assert_eq!(bend(&a,I),bend(&c,Input{direction:-1,..I}));
 }
 #[test]fn bad_geometry_and_no_output_capacity_fail_cleanly(){
  let a=[e(1,0,0.,0.),e(2,1,43.,13.)];
  assert_eq!(bend(&a,I).0,ResultHead::default());
  let mut p=[];assert_eq!(resolve(&[a[0]],&[A],I,&mut p),ResultHead::default());
 }
 #[test]fn active_branches_conserve_force_and_work(){
  let mut plate=e(1,0,0.,0.);plate.max_mm[0]=250.;
  let (r,p)=bend(&[plate,e(2,1,0.,50.),e(3,1,130.,50.)],Input{work_budget_j:225.,..I});
  assert_eq!(r.count,3);
  assert!((p[0].transmitted_n-p[1].reaction_n-p[2].reaction_n).abs()<EPS);
  assert!((r.spent_j-p[..3].iter().map(|p|p.local_work_j).sum::<f64>()).abs()<EPS);
 }
}

#[repr(C)]
#[derive(Clone,Copy,Debug,Default,PartialEq)]
pub struct StopImpulse {
 pub valid:u32,pub stop_id:u32,
 pub impacter_ns:f64,pub support_ns:f64,
 pub rebound_j:f64,pub dissipated_j:f64
}
/// Optional owning-solver handoff. Residual work becomes a normal contact
/// impulse only if earlier contact mechanics have not already resolved it.
/// No state update, so replay/verification cannot apply momentum twice.
#[no_mangle]
pub extern "C" fn rugid_texmat_stop_impulse_v1(r:ResultHead,mu_kg:f64,e:f64,unresolved_kinetic:u32)->StopImpulse{
 if unresolved_kinetic!=1||r.valid!=1||r.stopped!=1||r.first_stop_id==0||
     !r.unresolved_j.is_finite()||!(0. ..=5_000_000.).contains(&r.unresolved_j)||
     !mu_kg.is_finite()||!(0.01..=100_000.).contains(&mu_kg)||!e.is_finite()||
     !(0. ..=1.).contains(&e){return StopImpulse::default()}
 let j=(1.+e)*(2.*mu_kg*r.unresolved_j).sqrt();
 let rebound=r.unresolved_j*e*e;
 StopImpulse{valid:1,stop_id:r.first_stop_id,impacter_ns:-j,support_ns:j,rebound_j:rebound,dissipated_j:r.unresolved_j-rebound}
}
#[cfg(test)]
#[test]
fn no_double_impulse_balanced_stop_kinetic_handoff(){
 let result=ResultHead{valid:1,count:3,first_stop_id:3,stopped:1,travel_mm:70.,spent_j:92.,unresolved_j:520.,reaction_n:14900.};
 assert_eq!(rugid_texmat_stop_impulse_v1(result,185.,0.09,0),StopImpulse::default());
 let q=rugid_texmat_stop_impulse_v1(result,185.,0.09,1);
 assert_eq!(q.valid,1);assert_eq!(q.impacter_ns+q.support_ns,0.);
 assert!((q.rebound_j+q.dissipated_j-520.).abs()<1e-6);
 assert_eq!(rugid_texmat_stop_impulse_v1(result,185.,f64::NAN,1),StopImpulse::default());
}

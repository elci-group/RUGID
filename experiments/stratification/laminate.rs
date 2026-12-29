#[path = "../morphology/texmat_shatter.rs"]
mod texmat_shatter;
use texmat_shatter::*;
const C:u16=38;const R:u16=26;const S:u16=20;
const X:u32=370;const Y:u32=270;
const TIERS:[(&str,f64);3]=[("Weak",00.085),("Medium",00.220),("Strong",00.480)];
const PEEL_J:f64=15.;
fn pane()->(Field,Diff){
 let f=Field::bake(PotentialSpec{material_id:1,seed:4217,cols:C,rows:R,cell_mm:S,thickness_mm:5,
 toughness_uj_mm2:400,axis_x_percent:100,axis_y_percent:92,glass:Glass::Laminated}).unwrap();
 let mut d=Diff::new(&f);let mut spent=0;
 // A single prescribed impact history, discretised into three bounded
 // crack-propagation updates. This exact same plate fracture is reused.
 for _ in 0..3{let e=d.impact(&f,Impact{x_mm:X,y_mm:Y,budget_uj:6_400_000,max_cracks:128}).unwrap();
  assert!(e.spent_uj<=6_400_000);spent+=e.spent_uj;}
 assert!(spent<=19_200_000);
 (f,d)
}
#[derive(Debug,PartialEq)]
struct Case{released:Vec<u16>,held:Vec<u16>,spent:f64,broken:usize}
fn peel(reg:&[Region],g:f64,mut work:f64)->Case{
 let mut out=Case{released:Vec::new(),held:Vec::new(),spent:0.,broken:0};
 let mut queue=Vec::new();
 for r in reg.iter().filter(|r|r.support==Support::Interlayer){
  let a=f64::from(S)*f64::from(S)*r.ids.len() as f64;
  let mut dep=0.;
  for &i in &r.ids{
   let xx=f64::from((i%C)*S+S/2)-f64::from(X);
   let yy=f64::from((i/C)*S+S/2)-f64::from(Y);
   let ratio=(xx*xx+yy*yy)/(196.*196.);
   // Synthetic opening/shear work per area, identical across variants.
   dep+=0.38/((1.+ratio)*(1.+ratio));
  }
  let density=dep/r.ids.len() as f64;
  queue.push((density,r.ids[0],a,r));
 }
 queue.sort_by(|a,b|b.0.total_cmp(&a.0).then(a.1.cmp(&b.1)));
 for (density,_,area,r) in queue{
  // G in N/mm is numerically mJ/mm². No bond result modifies glass cracks.
  let energy_j=g*area*0.001;
  if density>=g&&energy_j<=work{
   out.released.extend_from_slice(&r.ids);out.broken+=1;
   work-=energy_j;out.spent+=energy_j;
  }else{out.held.extend_from_slice(&r.ids);}
 }
 out.released.sort_unstable();out.held.sort_unstable();out
}
fn main(){
 let (f,d)=pane();let regions=d.components(&f).unwrap();
 let frame=regions.iter().filter(|r|r.support==Support::Frame).map(|r|r.ids.len()).sum::<usize>();
 let mobile=regions.iter().filter(|r|r.support==Support::Interlayer).map(|r|r.ids.len()).sum::<usize>();
 assert_eq!(frame+mobile,usize::from(C*R));
 let cases=TIERS.iter().map(|&(label,g)|{
 let c=peel(&regions,g,PEEL_J);assert!(c.spent<=PEEL_J);
 assert_eq!(c.held.len()+c.released.len(),mobile);
 format!("{{\"label\":\"{label}\",\"bond_N_mm\":{g},\"released\":{:?},\"held\":{:?},\"work_j\":{},\"released_regions\":{}}}",c.released,c.held,c.spent,c.broken)
 }).collect::<Vec<_>>();
 let lines=d.cracked().map(|i|{let e=f.edges()[i as usize];format!("[{},{}]",e.a,e.b)}).collect::<Vec<_>>();
 let regions=regions.iter().filter(|r|r.support==Support::Interlayer).map(|r|format!("{:?}",r.ids)).collect::<Vec<_>>();
 println!("{{\"cols\":{C},\"rows\":{R},\"cell_mm\":{S},\"hit_mm\":[{X},{Y}],\"crack_count\":{},\"frame_cells\":{frame},\"candidate_cells\":{mobile},\"peel_budget_j\":{PEEL_J},\"cracks\":[{}],\"regions\":[{}],\"cases\":[{}]}}",lines.len(),lines.join(","),regions.join(","),cases.join(","));
}
#[cfg(test)] mod tests{
 use super::*;
 #[test]fn controlled_pair(){
  let (f,d)=pane();let r=d.components(&f).unwrap();let crack=d.cracked().collect::<Vec<_>>();
  let (strong,medium,weak)=(peel(&r,0.480,PEEL_J),peel(&r,0.220,PEEL_J),peel(&r,0.085,PEEL_J));
  assert!(strong.released.is_empty());assert!(weak.released.len()>medium.released.len()&&medium.released.len()>0);
  assert!(crack.len()>250);assert_eq!(d.cracked().collect::<Vec<_>>(),crack);
  assert_eq!(weak,peel(&r,0.085,PEEL_J));assert!(weak.spent<=PEEL_J);
 }
 #[test]fn zero_work_and_uncracked_no_release(){
  let(f,d)=pane();let r=d.components(&f).unwrap();assert!(peel(&r,0.085,0.).released.is_empty());
  let pristine=Diff::new(&f);assert!(peel(&pristine.components(&f).unwrap(),0.085,15.).released.is_empty());
 }
 #[test]fn every_cell_uses_original_page_and_accounting_closes(){
  let(f,d)=pane();let r=d.components(&f).unwrap();assert!(r.iter().all(|x|x.material_id==1));
  for (_,g) in TIERS{
   let c=peel(&r,g,PEEL_J);
   let n=c.held.len()+c.released.len();
   assert_eq!(n,r.iter().filter(|r|r.support==Support::Interlayer).map(|r|r.ids.len()).sum());
   let predicted=g*c.released.len() as f64*f64::from(S)*f64::from(S)*0.001;
   assert!((c.spent-predicted).abs()<1e-8);
  }
 }
}

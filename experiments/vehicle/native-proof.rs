mod contact_stack;
use contact_stack::*;
use std::{fs,env};
fn u32at(b:&[u8],i:usize)->u32{u32::from_le_bytes(b[i..i+4].try_into().unwrap())}
fn f64at(b:&[u8],i:usize)->f64{f64::from_le_bytes(b[i..i+8].try_into().unwrap())}
fn crc(b:&[u8])->u32{let mut a=0xffff_ffff_u32;for &v in b{a^=v as u32;for _ in 0..8{a=(a>>1)^(0xedb8_8320&0u32.wrapping_sub(a&1));}}!a}
fn decode(b:&[u8],mesh:&[u8],texcrc:u32)->Option<(Vec<Law>,Vec<Element>)>{
 if b.len()<40||mesh.len()<40||b.len()>16_384||&b[..8]!=b"TXMC\x02\0\0\0"||u32at(b,8)!=crc(mesh)||u32at(b,12)!=texcrc{return None}
 let l=u32at(b,16) as usize;let n=u32at(b,20) as usize;
 let binding=u32at(b,24) as usize;
 if l==0||n==0||l>MAX_PARTS||n>MAX_PARTS||binding==0||binding>128||u32at(b,28) as usize!=b.len()-40||
 b.len()!=40+48*l+64*n+16*binding||u32at(b,32)!=crc(&b[40..])||u32at(b,36)!=0||
 u32at(mesh,16) as usize!=binding||mesh.len()<40+binding*16{return None}
 // Validate every binding with the authentic optical/material-count pair
 // in the RGD table and hard-fail if a slot is missing or misregistered.
 for i in 0..binding{
  let mi=40+16*i;let a=40+48*l+64*n+16*i;
  let off=usize::try_from(u64::from_le_bytes(mesh[mi..mi+8].try_into().ok()?)).ok()?;
  let h=mesh.get(off..off.checked_add(40)?)?;
  let label=mesh.get(off.checked_add(40)?..off.checked_add(42)?)?;
  let part=(u32::from(label[0].checked_sub(b'0')?)*10)+u32::from(label[1].checked_sub(b'0')?);
  if part!=u32at(b,a)||u32at(h,4)!=u32at(b,a+4)||u32at(b,a+8) as usize>=l||
     u32at(h,12)/3!=u32at(b,a+12)||u32at(b,a+12)==0{return None}
 }
 let mut laws=Vec::new();for i in 0..l{
  let a=40+i*48;
  laws.push(Law{density_kg_m3:f64at(b,a),thickness_mm:f64at(b,a+8),stiffness_n_mm:f64at(b,a+16),
   yield_n:f64at(b,a+24),hardening_n_mm:f64at(b,a+32),stroke_mm:f64at(b,a+40)})
 }
 let mut el=Vec::new();for i in 0..n{
  let a=40+48*l+64*i;
  el.push(Element{id:u32at(b,a),law_id:u32at(b,a+4),
    min_mm:[f64at(b,a+8),f64at(b,a+16),f64at(b,a+24)],max_mm:[f64at(b,a+32),f64at(b,a+40),f64at(b,a+48)],
    enabled:u32at(b,a+56),reserved:u32at(b,a+60)})
 }
 Some((laws,el))
}
fn main(){
 let a:Vec<String>=env::args().collect();let mat=fs::read(&a[1]).unwrap();let mesh=fs::read(&a[2]).unwrap();let tex=fs::read(&a[3]).unwrap();
 let (laws,e)=decode(&mat,&mesh,crc(&tex)).unwrap();
 assert!(decode(&mat,&mesh,crc(&tex)^1).is_none());
 let mut corrupt=mat.clone();corrupt[36]^=1;assert!(decode(&corrupt,&mesh,crc(&tex)).is_none());
 let hit=Input{front_id:1,axis:2,direction:-1,reserved:0,work_budget_j:1450.,max_request_mm:240.};
 let mut x=[Patch::default();MAX_PARTS];let mut y=x;
 let z=resolve(&e,&laws,hit,&mut x);
 let free=resolve(&e[..1],&laws,hit,&mut y);
 assert_eq!((z.valid,z.count,z.first_stop_id,z.stopped),(1,4,4,1));
 assert!(free.travel_mm>z.travel_mm && z.unresolved_j>0. && x[..4].iter().all(|p|p.id!=5));
 assert!((x[0].transmitted_n-x[1].reaction_n).abs()<1e-7);
 assert!((x[1].transmitted_n-x[2].reaction_n).abs()<1e-7);
 assert!((z.spent_j+z.unresolved_j-hit.work_budget_j).abs()<1e-7);
 println!("{{\"travel_mm\":{},\"unobstructed_mm\":{},\"reaction_n\":{},\"spent_j\":{},\"unresolved_j\":{},\"stop_id\":{},\"patches\":[{}]}}",
 z.travel_mm,free.travel_mm,z.reaction_n,z.spent_j,z.unresolved_j,z.first_stop_id,
 x[..z.count as usize].iter().map(|p|format!("{{\"id\":{},\"parent\":{},\"displacement_mm\":{},\"residual_mm\":{},\"reaction_n\":{},\"transmitted_n\":{},\"support_n\":{},\"work_j\":{},\"touch_mm\":{}}}",
 p.id,p.parent,p.displacement_mm,p.residual_mm,p.reaction_n,p.transmitted_n,p.support_load_n,p.local_work_j,p.first_touch_mm)).collect::<Vec<_>>().join(","));
}

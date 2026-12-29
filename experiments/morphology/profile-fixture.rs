mod texmat_shatter;
use texmat_shatter::*;
use std::{fs,env};
fn main(){
 let crc:u32=env::args().nth(1).unwrap().parse().unwrap();
 let f=Field::bake(PotentialSpec{material_id:1,seed:4217,cols:70,rows:35,cell_mm:20,thickness_mm:5,
  toughness_uj_mm2:400,axis_x_percent:100,axis_y_percent:92,glass:Glass::Laminated}).unwrap();
 let bytes=encode_profile(&f,crc);
 fs::write("Saloon-Laminated-Windscreen.txmp",&bytes).unwrap();
 let field=decode_profile(&bytes,1,crc).unwrap();
 let mut diff=Diff::new(&field);
 let evt=diff.impact(&field,Impact{x_mm:440,y_mm:360,budget_uj:6_400_000,max_cracks:128}).unwrap();
 let pieces=diff.components(&field).unwrap();
 assert_eq!(pieces.iter().map(|r|r.ids.len()).sum::<usize>(),2450);
 let regions=pieces.iter().map(|r|format!("{{\"id\":{},\"cell_count\":{},\"material\":{},\"held\":{}}}",r.ids[0],r.ids.len(),r.material_id,r.support!=Support::Released)).collect::<Vec<_>>();
 let cuts=diff.cracked().map(|k|{let e=field.edges()[k as usize];format!("[{},{}]",e.a,e.b)}).collect::<Vec<_>>();
 println!("{{\"profile_bytes\":{},\"impact_mm\":[440,360],\"cols\":70,\"rows\":35,\"material_page\":1,\"parent_crc\":{},\"cracked_edges\":{},\"packed_patch_bytes\":{},\"used_uj\":{},\"regions\":[{}],\"cracks\":[{}]}}",bytes.len(),crc,evt.new_edges.len(),diff.sparse_payload_bytes(),evt.spent_uj,regions.join(","),cuts.join(","));
}

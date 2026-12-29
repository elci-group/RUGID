//! TexMat Morphology P0: immutable, deterministic planar fracture potential.
//! Geometry and material pages remain owned by the parent; events produce sparse RAM diffs.
use std::collections::BTreeSet;
const MAX_DIM: u16 = 128;
pub const MAX_EVENT_CRACKS: usize = 128;
pub const MAX_DIFF_CRACKS: usize = 4096;
const MAX_VISITS: usize = MAX_EVENT_CRACKS * 8;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Glass { Annealed, Tempered, Laminated }
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct PotentialSpec {
    pub material_id: u32,
    pub seed: u32,
    pub cols: u16,
    pub rows: u16,
    pub cell_mm: u16,
    pub thickness_mm: u16,
    /// 1 N/mm = 1000 microjoules per square millimetre.
    pub toughness_uj_mm2: u32,
    /// Relative X-axis vs Y-axis edge toughness in percent.
    pub axis_x_percent: u16,
    pub axis_y_percent: u16,
    pub glass: Glass,
}
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Error { InvalidField, InvalidImpact, WrongParent }

/// A baked crack-graph edge, separating two intact material cells.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub struct Edge { pub a: u16, pub b: u16, pub cost_uj: u64 }
#[derive(Debug)]
pub struct Field { spec: PotentialSpec, edges: Vec<Edge> }
fn mix(mut n: u32) -> u32 {
    n ^= n >> 16;
    n = n.wrapping_mul(0x7feb352d);
    n ^= n >> 15;
    n = n.wrapping_mul(0x846ca68b);
    n ^ (n >> 16)
}
impl Field {
    pub fn bake(spec: PotentialSpec) -> Result<Self, Error> {
        let PotentialSpec {cols:c,rows:r,cell_mm:s,thickness_mm:t,toughness_uj_mm2:g,
            axis_x_percent:x,axis_y_percent:y,..} = spec;
        if !(2..=MAX_DIM).contains(&c) || !(2..=MAX_DIM).contains(&r)
            || !(1..=1000).contains(&s) || !(1..=200).contains(&t)
            || !(1..=1_000_000).contains(&g)
            || !(1..=1000).contains(&x) || !(1..=1000).contains(&y) {
            return Err(Error::InvalidField);
        }
        let mut edges = Vec::with_capacity(usize::from(r)*(usize::from(c)-1)+usize::from(c)*(usize::from(r)-1));
        let base = u64::from(g)*u64::from(s)*u64::from(t);
        let mut push = |a,b,axis| {
            let h = mix(spec.seed ^ (edges.len() as u32).wrapping_mul(0xa24b_aed5));
            let weakness = match spec.glass {
                Glass::Tempered => 45 + h % 116,
                _ => 75 + h % 51
            };
            let cost = (base*u64::from(axis)*u64::from(weakness) / 10_000).max(1);
            edges.push(Edge {a,b,cost_uj:cost});
        };
        for row in 0..r { for col in 0..c-1 { let a=row*c+col; push(a,a+1,x); } }
        for row in 0..r-1 { for col in 0..c { let a=row*c+col; push(a,a+c,y); } }
        Ok(Self {spec,edges})
    }
    pub fn spec(&self) -> PotentialSpec { self.spec }
    pub fn edges(&self) -> &[Edge] { &self.edges }
    fn edges_at(&self, tile: u16) -> [Option<u16>; 4] {
        let w=self.spec.cols;
        let h=self.spec.rows;
        let x=tile%w;
        let y=tile/w;
        let v=w.saturating_sub(1)*h;
        [
            (x>0).then(|| y*(w-1)+x-1),
            (x+1<w).then(|| y*(w-1)+x),
            (y>0).then(|| v+(y-1)*w+x),
            (y+1<h).then(|| v+y*w+x),
        ]
    }
    fn coord(&self, tile:u16) -> (u16,u16) {(tile%self.spec.cols,tile/self.spec.cols)}
    pub fn cell_rect_mm(&self, tile:u16) -> Option<[u32;4]> {
        if tile>=self.spec.cols*self.spec.rows { return None; }
        let (x,y)=self.coord(tile);
        let s=u32::from(self.spec.cell_mm);
        let (x,y)=(u32::from(x)*s,u32::from(y)*s);
        Some([x,y,x+s,y+s])
    }
}

/// Solver receives only a bounded amount of available contact work, not raw kinetic energy.
#[derive(Debug, Clone, Copy)]
pub struct Impact { pub x_mm:u32,pub y_mm:u32,pub budget_uj:u64,pub max_cracks:u16 }
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Event {
    pub revision:u32, pub spent_uj:u64, pub visited_candidates:u16,
    pub new_edges:Vec<u16>, pub saturated:bool,
}
#[derive(Debug)]
pub struct Diff {
    parent: PotentialSpec,
    revision:u32,
    /// Canonically sorted edges changed relative to the unchanged baked parent.
    cracked: Box<[u16]>,
}
impl Diff {
    pub fn new(field:&Field) -> Self {
        Self {parent:field.spec,revision:0,cracked:Box::default()}
    }
    pub fn material_id(&self) -> u32 { self.parent.material_id }
    pub fn revision(&self) -> u32 { self.revision }
    pub fn cracked(&self) -> impl Iterator<Item=u16> + '_ { self.cracked.iter().copied() }
    pub fn sparse_payload_bytes(&self)->usize { self.cracked.len()*std::mem::size_of::<u16>() }
    fn for_field(&self,field:&Field)->Result<(),Error> {
        if field.spec==self.parent { Ok(()) } else { Err(Error::WrongParent) }
    }
    pub fn impact(&mut self, field:&Field, impact:Impact)->Result<Event,Error> {
        self.for_field(field)?;
        let s=u32::from(field.spec.cell_mm);
        let (ix,iy)=(impact.x_mm/s,impact.y_mm/s);
        if ix>=u32::from(field.spec.cols) || iy>=u32::from(field.spec.rows)
            || usize::from(impact.max_cracks)>MAX_EVENT_CRACKS {
            return Err(Error::InvalidImpact);
        }
        let mut new_edges=Vec::new();
        let limit=usize::from(impact.max_cracks).min(MAX_DIFF_CRACKS-self.cracked.len());
        if impact.budget_uj==0 || limit==0 { return Ok(Event {
            revision:self.revision,spent_uj:0,visited_candidates:0,new_edges,
            saturated:self.cracked.len()==MAX_DIFF_CRACKS
        }); }
        let origin=(ix as u16,iy as u16);
        let mut frontier=BTreeSet::new();
        let mut seen=BTreeSet::new();
        let add = |tile,frontier:&mut BTreeSet<(u64,u16)>,seen:&mut BTreeSet<u16>| {
            let (x,y)=field.coord(tile);
            let distance=u64::from(origin.0.abs_diff(x))+u64::from(origin.1.abs_diff(y));
            for edge in field.edges_at(tile).into_iter().flatten() {
                if seen.len()>=MAX_VISITS {break}
                if seen.insert(edge) {
                    // Deterministic radial attenuation proxy; it affects order, not ledger cost.
                    let cost=field.edges[usize::from(edge)].cost_uj;
                    frontier.insert(((distance+4)*cost,edge));
                }
            }
        };
        add(origin.1*field.spec.cols+origin.0,&mut frontier,&mut seen);
        let mut spent=0;
        let mut visits=0;
        while let Some((_,id))=frontier.pop_first() {
            if new_edges.len()>=limit {break}
            visits+=1;
            let edge=field.edges[usize::from(id)];
            if self.cracked.binary_search(&id).is_err() {
                if edge.cost_uj>impact.budget_uj-spent {continue}
                spent+=edge.cost_uj;
                new_edges.push(id);
            }
            add(edge.a,&mut frontier,&mut seen);
            add(edge.b,&mut frontier,&mut seen);
        }
        if !new_edges.is_empty() {
            self.revision=self.revision.saturating_add(1);
            new_edges.sort_unstable();
            let mut merge=Vec::with_capacity(self.cracked.len()+new_edges.len());
            let mut old=self.cracked.iter().copied().peekable();
            for &id in &new_edges {
                while old.peek().is_some_and(|&p| p<id) {
                    merge.push(old.next().expect("peeked edge"));
                }
                merge.push(id);
            }
            merge.extend(old);
            self.cracked=merge.into_boxed_slice();
        }
        Ok(Event{revision:self.revision,spent_uj:spent,visited_candidates:visits,new_edges,
            saturated:self.cracked.len()==MAX_DIFF_CRACKS})
    }
    /// Explicit, bounded analysis of connected cracked components. Not part of the hot impact path.
    /// A perimeter-connected component is frame-supported; a laminated interior island stays
    /// on its parent interlayer. No new independent body is created by crack marking alone.
    pub fn components(&self,field:&Field)->Result<Vec<Region>,Error> {
        self.for_field(field)?;
        let w=field.spec.cols;
        let h=field.spec.rows;
        let mut visited=vec![false;usize::from(w*h)];
        let mut out=Vec::new();
        let mut stack=Vec::new();
        for root in 0..w*h {
            if visited[usize::from(root)] {continue}
            visited[usize::from(root)]=true;
            stack.push(root);
            let mut ids=Vec::new();
            let mut perimeter=false;
            while let Some(tile)=stack.pop() {
                ids.push(tile);
                let (x,y)=field.coord(tile);
                perimeter|=x==0||y==0||x+1==w||y+1==h;
                for id in field.edges_at(tile).into_iter().flatten() {
                    if self.cracked.binary_search(&id).is_ok(){continue}
                    let edge=field.edges[usize::from(id)];
                    let other=if edge.a==tile{edge.b}else{edge.a};
                    if !visited[usize::from(other)] {
                        visited[usize::from(other)]=true;
                        stack.push(other);
                    }
                }
            }
            ids.sort_unstable();
            let support=if perimeter{Support::Frame}
                else if field.spec.glass==Glass::Laminated{Support::Interlayer}
                else{Support::Released};
            out.push(Region{material_id:field.spec.material_id,ids,support});
        }
        Ok(out)
    }
}
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Support { Frame, Interlayer, Released }
#[derive(Debug, Clone, PartialEq, Eq)]
pub struct Region { pub material_id:u32,pub ids:Vec<u16>,pub support:Support }
/// Projections/lights supply independent votes. Physics leases cannot be lost because a region
/// is subpixel; a light-visible microscopic shard is still represented as an optical aggregate.
#[derive(Debug,Clone,Copy,PartialEq,Eq)]
pub enum Tier { NearBody, SimplifiedBody, Cluster, OpticalAggregate, Dormant }
pub fn tier(support:Support, interaction:bool, projected_diameter_q8:u16, optical_vote:bool)->Tier {
    if support==Support::Released && interaction { Tier::NearBody }
    else if support==Support::Released && projected_diameter_q8>=4*256 {Tier::SimplifiedBody}
    else if projected_diameter_q8>=256 { Tier::Cluster }
    else if optical_vote { Tier::OpticalAggregate }
    else { Tier::Dormant }
}

#[cfg(test)]
mod tests {
    use super::*;
    fn spec(glass: Glass)->PotentialSpec{PotentialSpec{material_id:91,seed:12,cols:12,rows:12,cell_mm:25,
        thickness_mm:5,toughness_uj_mm2:400,axis_x_percent:100,axis_y_percent:100,glass}}
    fn hit(x:u32,y:u32,energy:u64,max:u16)->Impact{Impact{x_mm:x,y_mm:y,budget_uj:energy,max_cracks:max}}
    #[test] fn deterministic_parent_and_event() {
        let f=Field::bake(spec(Glass::Tempered)).unwrap();
        let g=Field::bake(spec(Glass::Tempered)).unwrap();
        assert_eq!(f.edges(),g.edges());
        let mut a=Diff::new(&f);let mut b=Diff::new(&g);
        assert_eq!(a.impact(&f,hit(149,147,1_000_000,48)),b.impact(&g,hit(149,147,1_000_000,48)));
        assert_eq!(f.edges(),g.edges());assert_eq!(a.material_id(),91);
    }
    #[test] fn budget_and_visit_caps() {
        let f=Field::bake(spec(Glass::Annealed)).unwrap();let mut d=Diff::new(&f);
        let e=d.impact(&f,hit(150,150,90_000,1)).unwrap();
        assert_eq!(e.new_edges.len(),1);assert!(e.spent_uj<=90_000);
        assert_eq!(e.spent_uj,f.edges()[usize::from(e.new_edges[0])].cost_uj);
        assert!(usize::from(e.visited_candidates)<=MAX_VISITS);
        assert_eq!(d.sparse_payload_bytes(),2);
    }
    #[test] fn bad_parent_and_bad_coordinates_do_not_mutate() {
        let f=Field::bake(spec(Glass::Annealed)).unwrap();let mut d=Diff::new(&f);
        let g=Field::bake(PotentialSpec {seed:13,..f.spec()}).unwrap();
        assert_eq!(d.impact(&g,hit(34,50,u64::MAX,10)),Err(Error::WrongParent));
        assert_eq!(d.impact(&f,hit(300,10,u64::MAX,10)),Err(Error::InvalidImpact));
        assert_eq!(d.impact(&f,hit(10,10,u64::MAX,129)),Err(Error::InvalidImpact));
        let e=d.impact(&f,hit(10,10,1,1)).unwrap();
        assert_eq!(e.revision,0);assert_eq!(d.sparse_payload_bytes(),0);
    }
    #[test] fn location_changes_crack_path() {
        let f=Field::bake(spec(Glass::Annealed)).unwrap();
        let a=Diff::new(&f).impact(&f,hit(0,0,90_000,1)).unwrap();
        let b=Diff::new(&f).impact(&f,hit(290,290,90_000,1)).unwrap();
        assert_eq!(a.new_edges.len(),1);assert_eq!(b.new_edges.len(),1);assert_ne!(a.new_edges,b.new_edges);
    }
    #[test] fn fracture_is_irreversible_and_unique() {
        let f=Field::bake(spec(Glass::Annealed)).unwrap();let mut d=Diff::new(&f);
        let a=d.impact(&f,hit(150,150,100_000,1)).unwrap();
        let b=d.impact(&f,hit(150,150,100_000,1)).unwrap();
        assert_ne!(a.new_edges,b.new_edges);assert_eq!(b.revision,2);
        assert_eq!(d.cracked().count(),2);
        assert_eq!(d.impact(&f,hit(150,150,0,10)).unwrap().revision,2);
    }
    #[test] fn laminate_holds_a_cracked_interior_region() {
        for (kind,expect) in [(Glass::Laminated,Support::Interlayer),(Glass::Annealed,Support::Released)] {
            let f=Field::bake(spec(kind)).unwrap();let mut d=Diff::new(&f);let tile=4*f.spec.cols+4;
            let mut seams:Vec<_>=f.edges_at(tile).into_iter().flatten().collect();
            seams.sort_unstable();
            d.cracked=seams.into_boxed_slice();
            let regions=d.components(&f).unwrap();
            assert_eq!(regions.len(),2);
            assert_eq!(regions.iter().map(|r|r.ids.len()).sum::<usize>(),144);
            assert!(regions.iter().any(|r|r.ids==[tile]&&r.support==expect&&r.material_id==91));
            assert_eq!(f.cell_rect_mm(tile),Some([100,100,125,125]));
        }
    }
    #[test] fn optics_can_keep_subpixel_fragment_visible() {
        assert_eq!(tier(Support::Released,false,2,true),Tier::OpticalAggregate);
        assert_eq!(tier(Support::Released,true,0,false),Tier::NearBody);
        assert_eq!(tier(Support::Released,false,2,false),Tier::Dormant);
    }
    #[test] fn object_diff_and_candidates_are_hard_bounded() {
        let f=Field::bake(PotentialSpec{cols:128,rows:128,..spec(Glass::Tempered)}).unwrap();
        let mut d=Diff::new(&f);
        for i in 0..200 {
            let x=(i*433)%3199;let y=(i*601)%3199;
            let e=d.impact(&f,hit(x,y,u64::MAX,128)).unwrap();
            assert!(usize::from(e.visited_candidates)<=MAX_VISITS);
            assert!(e.new_edges.len()<=128);
        }
        assert_eq!(d.cracked.len(),4096);
        assert!(d.impact(&f,hit(10,10,u64::MAX,128)).unwrap().saturated);
    }
}

// TXMP v1 companion binds the field to the immutable optical page identity.
// Costs are stored, not recomputed at runtime from the authored seed.
pub fn asset_crc(bytes:&[u8])->u32{
 let mut reg=0xffff_ffffu32;
 for &v in bytes{reg^=u32::from(v);for _ in 0..8{reg=(reg>>1)^(0xedb8_8320u32 & (0u32.wrapping_sub(reg&1)));}}
 !reg
}
pub fn encode_profile(field:&Field,page_crc:u32)->Vec<u8>{
 let s=field.spec;
 let mut out=Vec::with_capacity(48+field.edges.len()*8);
 out.extend(b"TXMP\x01\0\0\0");
 out.extend(s.material_id.to_le_bytes());out.extend(page_crc.to_le_bytes());out.extend(s.seed.to_le_bytes());
 for x in [s.cols,s.rows,s.cell_mm,s.thickness_mm,s.axis_x_percent,s.axis_y_percent]{out.extend(x.to_le_bytes())}
 out.extend(s.toughness_uj_mm2.to_le_bytes());
 out.extend((s.glass as u32).to_le_bytes());out.extend((field.edges.len() as u32).to_le_bytes());
 out.extend(0u32.to_le_bytes());
 for edge in &field.edges {out.extend(edge.cost_uj.to_le_bytes())}
 let sum=asset_crc(&out[48..]);out[44..48].copy_from_slice(&sum.to_le_bytes());
 out
}
pub fn decode_profile(b:&[u8],page: u32,page_crc:u32)->Result<Field,Error>{
 if b.len()<48||b.len()>48+8*32512||&b[..8]!=b"TXMP\x01\0\0\0"{return Err(Error::InvalidField)}
 let u16at=|i:usize|u16::from_le_bytes([b[i],b[i+1]]);
 let u32at=|i:usize|u32::from_le_bytes([b[i],b[i+1],b[i+2],b[i+3]]);
 if u32at(8)!=page||u32at(12)!=page_crc{return Err(Error::WrongParent)}
 let glass=match u32at(36){0=>Glass::Annealed,1=>Glass::Tempered,2=>Glass::Laminated,_=>return Err(Error::InvalidField)};
 let spec=PotentialSpec{material_id:page,seed:u32at(16),cols:u16at(20),rows:u16at(22),cell_mm:u16at(24),thickness_mm:u16at(26),
  axis_x_percent:u16at(28),axis_y_percent:u16at(30),toughness_uj_mm2:u32at(32),glass};
 if !valid_spec(spec)||u32at(44)!=asset_crc(&b[48..]){return Err(Error::InvalidField)}
 let count=usize::from(spec.rows)*usize::from(spec.cols-1)+usize::from(spec.cols)*usize::from(spec.rows-1);
 if u32at(40) as usize!=count||b.len()!=48+8*count{return Err(Error::InvalidField)}
 // Derive only the fixed grid connectivity; retain the exact cooked costs.
 let mut edges=Vec::with_capacity(count);
 let mut add=|a:u16,to:u16|{
   let i=48+edges.len()*8;let cost_uj=u64::from_le_bytes(b[i..i+8].try_into().unwrap());
   edges.push(Edge{a,b:to,cost_uj});
 };
 let c=spec.cols;let r=spec.rows;
 for y in 0..r{for x in 0..c-1{let a=y*c+x;add(a,a+1);}}
 for y in 0..r-1{for x in 0..c{let a=y*c+x;add(a,a+c);}}
 if edges.iter().any(|e|e.cost_uj==0||e.cost_uj>32_000_000_000_000){return Err(Error::InvalidField)}
 Ok(Field{spec,edges})
}
fn valid_spec(s:PotentialSpec)->bool{
 (2..=MAX_DIM).contains(&s.cols)&&(2..=MAX_DIM).contains(&s.rows)&&(1..=1000).contains(&s.cell_mm)
 &&(1..=200).contains(&s.thickness_mm)&&(1..=1_000_000).contains(&s.toughness_uj_mm2)
 &&(1..=1000).contains(&s.axis_x_percent)&&(1..=1000).contains(&s.axis_y_percent)
}
pub struct Runtime{field:Field,diff:Option<Diff>}
#[repr(C)]
pub struct Reply {pub ok:u32,pub revision:u32,pub spent_uj:u64,pub edges:u32,pub visited:u32,pub saturated:u32}
/// SAFETY: ptr must identify readable data of the stated length, held until this call exits.
#[no_mangle]
pub unsafe extern "C" fn rugid_txmp_open(ptr:*const u8,len:usize,page:u32,page_crc:u32)->*mut Runtime{
 if ptr.is_null()||!(48..=48+8*32512).contains(&len){return std::ptr::null_mut()}
 let data=unsafe{std::slice::from_raw_parts(ptr,len)};
 match decode_profile(data,page,page_crc){Ok(field)=>Box::into_raw(Box::new(Runtime{field,diff:None})),_=>std::ptr::null_mut()}
}
/// SAFETY: rt is null or one exclusively borrowed live runtime. No concurrent mutation.
#[no_mangle]
pub unsafe extern "C" fn rugid_txmp_hit(rt:*mut Runtime,x_mm:u32,y_mm:u32,budget_uj:u64,max_cracks:u16)->Reply{
 let failure=Reply{ok:0,revision:0,spent_uj:0,edges:0,visited:0,saturated:0};
 let Some(r)=(unsafe{rt.as_mut()})else{return failure};
 let change=r.diff.get_or_insert_with(||Diff::new(&r.field));
 match change.impact(&r.field,Impact{x_mm,y_mm,budget_uj,max_cracks}){
  Ok(e)=>Reply{ok:1,revision:e.revision,spent_uj:e.spent_uj,edges:change.cracked().count() as u32,visited:e.visited_candidates as u32,saturated:e.saturated as u32},Err(_)=>failure
 }
}
/// SAFETY: rt uniquely owns a live runtime returned by open, or is null.
#[no_mangle]
pub unsafe extern "C" fn rugid_txmp_drop(rt:*mut Runtime){if !rt.is_null(){drop(unsafe{Box::from_raw(rt)})}}
/// SAFETY: a live runtime and a writable buffer of cap u16s (or null).
#[no_mangle]
pub unsafe extern "C" fn rugid_txmp_sparse_edges(rt:*const Runtime,buf:*mut u16,cap:usize)->usize{
 let Some(r)=(unsafe{rt.as_ref()})else{return 0};
 let Some(diff)=r.diff.as_ref()else{return 0};
 let n=diff.sparse_payload_bytes()/2;
 if !buf.is_null()&&cap>=n {for (i,edge) in diff.cracked().enumerate(){unsafe{buf.add(i).write(edge)}}}
 n
}
#[cfg(test)]
#[test]
fn compiled_sidecar_binds_optical_page_and_rejects_invalid_profile(){
 let f=Field::bake(PotentialSpec{material_id:1,seed:34,cols:31,rows:20,cell_mm:16,thickness_mm:5,
   toughness_uj_mm2:310,axis_x_percent:100,axis_y_percent:88,glass:Glass::Laminated}).unwrap();
 let b=encode_profile(&f,23);
 let s=decode_profile(&b,1,23).unwrap();assert_eq!(s.edges(),f.edges());assert_eq!(s.spec(),f.spec());
 assert!(matches!(decode_profile(&b,1,24),Err(Error::WrongParent)));
 assert!(decode_profile(&b[..b.len()-1],1,23).is_err());
 let mut bad=b.clone();bad[48..56].fill(0);assert!(decode_profile(&bad,1,23).is_err());
 let r=unsafe{rugid_txmp_open(b.as_ptr(),b.len(),1,23)};assert!(!r.is_null());
 assert_eq!(unsafe{rugid_txmp_sparse_edges(r,std::ptr::null_mut(),0)},0);
 let rep=unsafe{rugid_txmp_hit(r,100,90,800_000,40)};assert_eq!(rep.ok,1);assert!(rep.edges>0&&rep.edges<=40);
 let mut out=[u16::MAX;64];
 assert_eq!(unsafe{rugid_txmp_sparse_edges(r,out.as_mut_ptr(),63)},rep.edges as usize);
 assert!(out[..rep.edges as usize].windows(2).all(|c|c[0]<c[1]));
 unsafe{rugid_txmp_drop(r)};
}

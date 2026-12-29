#define main native_proof_entry
#include "native-grove.cpp"
#undef main
int main(){
 auto g=build(500000,45);auto& s=g.leaf;auto id=s.checksum(),canonical=canonical_checksum(g);
 auto p=std::make_unique<Park>();auto a=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{}),b=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});
 a->resolution(1);b->resolution(1);a->foliageOptics=b->foliageOptics=true;a->useLuminar=b->useLuminar=true;
 Stream x(*a),y(*b);y.incrementalMode=true;y.parallelGeometry=true;y.parallelQuant=true;x.buildWood(g);y.buildWood(g);
 uint64_t cells=0,tiles=0,raw=0;double referenceMs=0,candidateMs=0;
 for(unsigned tick=20;tick<50;tick++){
  x.tick=y.tick=tick;x.ensureField();y.ensureField();auto& f=a->opticalField;auto& q=b->opticalField;
  assert(f.W==q.W&&f.H==q.H&&f.D==q.D&&f.occupied==q.occupied&&f.nLeaf==q.nLeaf&&f.nWood==q.nWood&&f.overflows==q.overflows&&f.saturations==q.saturations&&f.depositQ==q.depositQ&&f.storedQ==q.storedQ&&f.projectedArea==q.projectedArea&&f.opticalArea==q.opticalArea&&x.fieldHash==y.fieldHash);
  for(size_t t=0;t<f.cells.size();t++){assert(bool(f.cells[t])==bool(q.cells[t]));if(f.cells[t]){size_t n=256*f.D;assert(std::equal(f.cells[t].get(),f.cells[t].get()+n,q.cells[t].get()));tiles++;cells+=n;}}
  assert(s.checksum()==id&&canonical_checksum(g)==canonical);raw+=f.depositQ;referenceMs+=x.fieldMs;candidateMs+=y.fieldMs;
 }
 std::cout<<"actual_wind_ticks=30 active_leaves=500000 exact_prefix_cells="<<cells<<" exact_tiles="<<tiles<<" exact_raw_deposit_sum="<<raw<<" projected_area_exact=1 saturation_events_exact=1 prior_field_hash_exact=1 stable_carrier_exact=1 peak_candidate_cache="<<y.cacheBytes()<<" reference_field_ms="<<referenceMs<<" candidate_field_ms="<<candidateMs<<"\n";
}

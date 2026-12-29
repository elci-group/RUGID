#define main native_proof_entry
#include "native-grove.cpp"
#undef main
int main(){
 auto g=build(500000,45);auto& s=g.leaf;auto id=s.checksum(),canonical=canonical_checksum(g);
 auto p=std::make_unique<Park>();auto a=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{}),b=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});
 a->resolution(1);b->resolution(1);a->foliageOptics=b->foliageOptics=true;a->useLuminar=b->useLuminar=true;
 Stream x(*a),y(*b);y.incrementalMode=true;y.parallelGeometry=true;y.parallelQuant=true;y.reusePose=true;y.visibilityEarly=true;y.quantRing=true;x.buildWood(g);y.buildWood(g);
 uint64_t cells=0,tiles=0,raw=0,poseChecks=0;double referenceMs=0,candidateMs=0;
 for(unsigned tick=20;tick<50;tick++){
  x.tick=y.tick=tick;x.ensureField();y.ensureField();auto& f=a->opticalField;auto& q=b->opticalField;
  assert(f.W==q.W&&f.H==q.H&&f.D==q.D&&f.occupied==q.occupied&&f.nLeaf==q.nLeaf&&f.nWood==q.nWood&&f.overflows==q.overflows&&f.saturations==q.saturations&&f.depositQ==q.depositQ&&f.storedQ==q.storedQ&&f.projectedArea==q.projectedArea&&f.opticalArea==q.opticalArea&&x.fieldHash==y.fieldHash);
  for(size_t t=0;t<f.cells.size();t++){assert(bool(f.cells[t])==bool(q.cells[t]));if(f.cells[t]){size_t n=256*f.D;assert(std::equal(f.cells[t].get(),f.cells[t].get()+n,q.cells[t].get()));tiles++;cells+=n;}}
  if(tick==20||tick==29||tick==39||tick==49)for(size_t i=0;i<s.n();i++)if(s.flags[i]&1){
   V p=Stream::sway(vv(s.pos(i)),tick);float yaw=2*pi*s.yaw[i]/65536.f,phase=2*pi*s.phase[i]/65536.f,pitch=(float(s.pitch[i])/65535.f-.5f)*pi;
   float flutter=.014f*sinf(tick*.21f+phase);p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*sinf(tick*.14f+phase);
   V axis={cosf(yaw)*cosf(pitch),sinf(pitch),sinf(yaw)*cosf(pitch)},edge=cross(axis,Y).normal();if(edge.dot(edge)<.1f)edge={1,0,0};V normal=cross(edge,axis).normal();
   auto same=[](V a,V b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};auto& z=y.pose[i];assert(same(p,z.p)&&same(axis,z.axis)&&same(edge,z.edge)&&same(normal,z.n));poseChecks++;
  }
  assert(s.checksum()==id&&canonical_checksum(g)==canonical);raw+=f.depositQ;referenceMs+=x.fieldMs;candidateMs+=y.fieldMs;
 }
 // Independent arbitrary tiles, including absent and all-zero, and mixed prefix values.
 uint64_t zeroCases=0;for(unsigned n=1;n<65;n++){OpticalField random;random.W=n+15;random.H=n+1;random.D=n;random.cells.resize(9);
 for(unsigned t=0;t<9;t++)if((n+t)%3){auto& q=random.cells[t];q=std::make_unique<uint16_t[]>(256*n);for(size_t k=0;k<256*n;k++)if((k+t+n)%17==0)q[k]=uint16_t(T::mix(uint64_t(n)*k+t));}
 assert(random.hash()==Stream::hashZeroSkip(random));zeroCases++;}
 struct rusage ru{};getrusage(RUSAGE_SELF,&ru);assert(uint64_t(ru.ru_maxrss)*1024<256000000);
 std::cout<<"pose_exact_checks="<<poseChecks<<" hash_arbitrary_cases="<<zeroCases<<" peakRSSKiB="<<ru.ru_maxrss<<" actual_wind_ticks=30 active_leaves=500000 exact_prefix_cells="<<cells<<" exact_tiles="<<tiles<<" exact_raw_deposit_sum="<<raw<<" projected_area_exact=1 saturation_events_exact=1 prior_field_hash_exact=1 stable_carrier_exact=1 peak_candidate_cache="<<y.cacheBytes()<<" quant_staging="<<y.quantBuffer.capacity()*sizeof(IncrementalField::QuantEval)<<" reference_field_ms="<<referenceMs<<" candidate_field_ms="<<candidateMs<<"\n";
}

#define main native_proof_entry
#include "native-grove.cpp"
#undef main
int main(){
 auto g=build(500000,45);auto id=g.leaf.checksum(),canonical=canonical_checksum(g);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 f->resolution(1);f->foliageOptics=false;f->useLuminar=false;Stream z(*f);z.reuseTube=z.reusePose=true;z.buildWood(g);
 uint64_t vertices=0,axial=0,caps=0,slots=0,hits=0,miss=0,fall=0;size_t peak=0;
 auto same=[](V a,V b){return a.x==b.x&&a.y==b.y&&a.z==b.z;};
 for(unsigned j=0;j<5;j++){
  V eye=j<2?V{0,35,-120}:j<4?V{15,6,-15}:V{1,3,-3};
  z.reset(eye,{0,8,0},j<2?1.7f:.85f,20+j,false);z.woodAll(g);
  for(size_t i=0;i<z.tubes.size();i++){
   const auto&q=z.tubes[i];if(!q.R)continue;auto&st=z.stemCache[i];const auto&b=st.b;V anchor=vv(g.leaf.trees.at(st.ti).anchor);
   assert(q.ring.size()==size_t(q.N+1)*q.R);
   float arc=st.arc;for(unsigned k=0;k<=q.N;k++){uint16_t t=k*65535/q.N;
    if(k)arc+=(vu(C::point_um(b,t))-vu(C::point_um(b,(k-1)*65535/q.N))).length();
    assert(arc==q.axial[k]);axial++;
    for(unsigned a=0;a<q.R;a++){assert(same(anchor+vu(C::surface_um(b,t,a*32/q.R)),q.ring[k*q.R+a]));vertices++;}
    if(k==0||k==q.N){assert(same(anchor+vu(C::point_um(b,t)),q.cap[k!=0]));caps++;}
   }slots++;
  }
  assert(z.tubePoints<=z.tubePointLimit);peak=std::max(peak,z.tubePoints);hits+=z.tubeHits;miss+=z.tubeMiss;fall+=z.tubeFallback;
  assert(g.leaf.checksum()==id&&canonical_checksum(g)==canonical);
 }
 z.buildWood(g);assert(z.tubePoints==0);for(auto&q:z.tubes)assert(q.R==0&&q.ring.empty());
 struct rusage ru{};getrusage(RUSAGE_SELF,&ru);assert(uint64_t(ru.ru_maxrss)*1024<256000000);
 std::cout<<"actual_500k_wood_cache_slots_checked="<<slots<<" exact_static_vertices="<<vertices<<" exact_arc_values="<<axial<<" exact_cap_values="<<caps<<" cache_hits="<<hits<<" cache_misses="<<miss<<" bounded_fallbacks="<<fall<<" max_cached_points="<<peak<<" rebuild_invalidation_exact=1 peakRSSKiB="<<ru.ru_maxrss<<std::endl;
}

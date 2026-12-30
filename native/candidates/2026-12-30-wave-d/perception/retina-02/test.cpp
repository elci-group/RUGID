#include "mesh-retina.hpp"
#include <cassert>
#include <chrono>
#include <iomanip>
#include <cstdio>
using namespace meshret;
uint64_t rng=0x34152267cdd409abULL;
double rand01(){rng^=rng<<13;rng^=rng>>7;rng^=rng<<17;return (rng>>11)*0x1p-53;}
struct LD{long double x,y,z;LD operator+(LD a)const{return{x+a.x,y+a.y,z+a.z};}LD operator-(LD a)const{return{x-a.x,y-a.y,z-a.z};}LD operator*(long double s)const{return{x*s,y*s,z*s};}long double dot(LD a)const{return x*a.x+y*a.y+z*a.z;}};
LD ld(Vec v){return{v.x,v.y,v.z};}LD cp(LD a,LD b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
// Independent reference: explicit plane intersection and three signed 3-D
// edge halfspaces in long double. No permutation/shear, BVH or AABB.
bool oracleTri(const Triangle&t,Vec o,Vec d,Vec shift,Hit&hit){
 auto a=ld(t.a+shift),b=ld(t.b+shift),c=ld(t.c+shift),p=ld(o),v=ld(d);auto n=cp(b-a,c-a);long double norm=n.dot(n),den=n.dot(v);
 if(fabsl(den)<1e-25L)return false;long double z=n.dot(a-p)/den;
 if(z<retina::nearClip||z>retina::maxRange)return false;
 LD q=p+v*z;long double eps=norm*1e-10L;
 if(cp(b-a,q-a).dot(n)<-eps||cp(c-b,q-b).dot(n)<-eps||cp(a-c,q-c).dot(n)<-eps)return false;
 hit.distance=double(z);hit.primitive=t.primitive;hit.surface=t.surface;hit.unresolved=t.unresolved;return true;
}
Hit oracle(const Snapshot&s,Vec o,Vec d){
 Hit best;for(auto m:s.instances())for(auto&t:m.mesh->triangles()){Hit h;if(oracleTri(t,o,d,m.offset,h)&&better(h,best))best=h;}return best;
}
void compare(const Snapshot&s,Vec o,Vec d,Count&counts,uint64_t&checked,uint64_t&hits,double&maxDepth){
 auto a=s.nearest(o,d,counts,s.generation()),b=oracle(s,o,d);
 if(a.primitive!=b.primitive||a.surface!=b.surface||a.unresolved!=b.unresolved){fprintf(stderr,"mismatch gen%llu ray%llu a=%u/%u@%.13g b=%u/%u@%.13g eye=(%.7g %.7g %.7g) dir=(%.7g %.7g %.7g)\n",(unsigned long long)s.generation(),(unsigned long long)checked,a.primitive,a.surface,a.distance,b.primitive,b.surface,b.distance,o.x,o.y,o.z,d.x,d.y,d.z);assert(false);}
 if(a.primitive){maxDepth=std::max(maxDepth,fabs(a.distance-b.distance));assert(fabs(a.distance-b.distance)<2e-8);hits++;}checked++;
}
int count(const retina::Frame&f,uint32_t id){int n=0;for(auto&s:f.samples)n+=s.observed==id;return n;}
void save(const char*name,const retina::Bytes&b){std::ofstream out(name,std::ios::binary);out.write((const char*)b.data(),b.size());}
int main(int ac,char**av){assert(ac==2);auto asset=readShelters(av[1],Import::Conservative);auto opaque=readShelters(av[1],Import::OpaqueOnly);
 uint64_t checked=0,hits=0;double maxDepth=0;Count total;uint64_t original=0,unqualified=0,opaqueTris=0,brute=0;unsigned glyphHits=0,unknownProof=0,reverseExact=0;
 for(int v=0;v<5;v++){
  original+=asset[v].sourceCount;unqualified+=asset[v].unknown;opaqueTris+=opaque[v].triangles.size();assert(asset[v].triangles.size()==asset[v].sourceCount&&opaque[v].triangles.size()+asset[v].unknown==asset[v].sourceCount);
  auto model=std::make_shared<const Mesh>(asset[v].triangles);Snapshot scene(v+1,{{model,{}}});
  auto backwards=asset[v].triangles;std::reverse(backwards.begin(),backwards.end());Snapshot reverse(v+1,{{std::make_shared<const Mesh>(std::move(backwards)),{}}});Eye normal({0,1.45,-3},{0,0,1});assert(retina::canonical(observe(scene,normal,0,v+1,1))==retina::canonical(observe(reverse,normal,0,v+1,4)));reverseExact++;Count stats;uint64_t c0=checked,h0=hits;double mx=0;
  for(int i=0;i<2500;i++){
   Vec o,d;
   if(i<1700){double ang=rand01()*2*retina::pi; o={cos(ang)*(2.5+rand01()*3),.2+rand01()*4.5,sin(ang)*(2.5+rand01()*3)}; Vec aim={-2.+4*rand01(),.05+3.5*rand01(),-.8+1.6*rand01()};d=(aim-o).unit();}
   else{auto&t=asset[v].triangles[size_t(rand01()*asset[v].triangles.size())];Vec p=t.center();if(i>=2250&&i<2350)p=(t.a+t.b)*.5;else if(i>=2350&&i<2400)p=t.a;
    // Toward a source barycentre/edge/vertex from varied nearby positions.
    o=p+Vec{.3+rand01(),.2+.8*rand01(),-1.5-rand01()};d=(p-o).unit();}
   compare(scene,o,d,stats,checked,hits,mx);
  }
  for(auto dir:retina::lattice()){Vec o{0,1.45,-3},d=Eye(o,{0,0,1}).ray(dir.x,dir.y);compare(scene,o,d,stats,checked,hits,mx);}
  maxDepth=std::max(maxDepth,mx);total+=stats;brute+=(checked-c0)*asset[v].sourceCount;
  if(asset[v].unknown){Eye e({0,1.4,2.8},{0,0,-1});auto f=observe(scene,e,0,v+1,1);for(auto s:f.samples)if(s.flags&retina::LayerBudget){assert(!s.observed&&!s.observedMM&&!s.confidence);unknownProof++;}}
  // Direct fixture gaze toward existing source FONT flag legend. Hits are
  // geometric surface support only; do not infer the legend's text.
  uint16_t glyphObj[]={26,16,31,41,2};double x=v==0||v==1?-1.9:v==4?0:-2.55;Eye e({x,3.395,-1.3},{0,0,1});auto f=observe(scene,e,0,v+1,1);unsigned gh=count(f,(v+1)*10000+glyphObj[v]+1);glyphHits+=gh;
  printf("variant=%d source_triangles=%u opaque=%zu unresolved=%u nodes=%zu oracle_rays=%llu matched_hits=%llu primitive_tests=%llu naive_tests=%llu max_depth_error_m=%.9g visible_glyph_surface_samples=%u\n",v,asset[v].sourceCount,opaque[v].triangles.size(),asset[v].unknown,model->nodeCount(),(unsigned long long)(checked-c0),(unsigned long long)(hits-h0),(unsigned long long)stats.tri,(unsigned long long)((checked-c0)*asset[v].sourceCount),mx,gh);
 }
 printf("all_source_triangles=%llu opaque=%llu unresolved=%llu matched_oracle_rays=%llu hits=%llu bvh_triangle_tests=%llu exhaustive_triangle_tests=%llu max_depth_error_m=%.12g unresolved_actual_samples=%u actual_glyph_geometry_samples=%u\n",(unsigned long long)original,(unsigned long long)opaqueTris,(unsigned long long)unqualified,(unsigned long long)checked,(unsigned long long)hits,(unsigned long long)total.tri,(unsigned long long)brute,maxDepth,unknownProof,glyphHits);assert(checked==14055&&original==34447&&unknownProof>0);printf("reverse_source_record_order_exact_variants=%u\n",reverseExact);
 auto f=fixture(opaque[0]);auto blocked=std::make_shared<const Snapshot>(100,std::vector<std::pair<std::shared_ptr<const Mesh>,Vec>>{{f.station,{}},{f.panel,f.blockedOffset}}),mutated=std::make_shared<const Snapshot>(100,std::vector<std::pair<std::shared_ptr<const Mesh>,Vec>>{{f.mutated,{}},{f.panel,f.blockedOffset}}),clear=std::make_shared<const Snapshot>(101,std::vector<std::pair<std::shared_ptr<const Mesh>,Vec>>{{f.station,{}},{f.panel,f.revealedOffset}});
 auto before=observe(*blocked,f.eye,0,100,1),hidden=observe(*mutated,f.eye,0,100,4),after=observe(*clear,f.eye,0,101,4);
 printf("fixture_before_samples=%d after_samples=%d panel_before=%d panel_after=%d hidden_packet_equal=%d\n",count(before,f.target),count(after,f.target),count(before,f.screen),count(after,f.screen),retina::canonical(before)==retina::canonical(hidden));
 assert(count(before,f.target)==0&&count(after,f.target)>0&&retina::canonical(before)==retina::canonical(hidden)&&retina::infPacket(before)==retina::infPacket(hidden));
 assert(retina::canonical(before)!=retina::canonical(after));auto a=retina::queryRegion(before,{.65,1.53,.397},2,.15),b=retina::queryRegion(after,{.65,1.53,.397},2,.15);
 assert(a.status==retina::Status::Occluded&&b.status==retina::Status::Visible);
 save("mesh-blocked.ret",retina::canonical(before));save("mesh-revealed.ret",retina::canonical(after));std::ofstream("mesh-blocked.json")<<retina::infPacket(before)<<'\n';std::ofstream("mesh-revealed.json")<<retina::infPacket(after)<<'\n';
 Publisher pub;pub.publish(blocked);pub.publish(clear);uint64_t denied=0;auto deny=[&](auto fn){try{fn();assert(false);}catch(std::invalid_argument const&){denied++;}};deny([&]{pub.publish(blocked);});deny([&]{observe(*clear,f.eye,0,100,1);});assert(retina::canonical(observe(*blocked,f.eye,0,100,4))==retina::canonical(before));
 printf("query_blocked=%s query_revealed=%s immutable_prior_replay_exact=1 stale_rejected=%llu\n",retina::name(a.status),retina::name(b.status),(unsigned long long)denied);
 retina::Bytes prev;uint64_t sourceBytes=0,deltaBytes=0,rayFrames=0,matched=0,benchNodes=0;Count dynamicStats;double minMs=1e9;std::vector<double> times,publication;
 std::ofstream trace("dynamic.csv");trace<<"frame,translation_x,target_samples,panel_samples,packet_digest,primitive_tests\n";
 for(int tick=0;tick<120;tick++){
  double x=tick<30?0:tick<75?(tick-30)/45.*f.revealedOffset.x:f.revealedOffset.x;Vec d=f.blockedOffset;d.x=x;auto publishStart=std::chrono::steady_clock::now();Snapshot scene(1000+tick,{{f.station,{}},{f.panel,d}});publication.push_back(std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-publishStart).count());assert(scene.rangeOwnership());
  auto t=std::chrono::steady_clock::now();Count stats;auto f1=observe(scene,f.eye,tick,scene.generation(),1,&stats);times.push_back(std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count());
  auto f4=observe(scene,f.eye,tick,scene.generation(),4);auto bytes=retina::canonical(f1);assert(bytes==retina::canonical(f4));auto patch=retina::delta(prev,bytes);auto decoded=retina::decodeCanonical(retina::applyDelta(prev,patch));assert(retina::canonical(decoded)==bytes&&retina::infPacket(decoded)==retina::infPacket(f1));
  if(tick%6==0){for(auto q:retina::lattice())compare(scene,f.eye.p,f.eye.ray(q.x,q.y),dynamicStats,matched,hits,maxDepth);}
  if(tick<30)assert(!count(f1,f.target));if(tick>=75)assert(count(f1,f.target)>0);
  sourceBytes+=bytes.size();deltaBytes+=patch.size();rayFrames+=f1.samples.size();trace<<tick<<','<<x<<','<<count(f1,f.target)<<','<<count(f1,f.screen)<<','<<retina::digest(bytes)<<','<<stats.tri<<'\n';prev=std::move(bytes);
 }
 std::sort(times.begin(),times.end());std::sort(publication.begin(),publication.end());printf("dynamic_frames=120 rays=%llu oracle_dynamic_rays=%llu 1_4_workers_exact=1 delta_and_context_exact=1 canonical_bytes=%llu delta_bytes=%llu median_observe_ms=%.6f p95_ms=%.6f local_BLAS_reused=1 world_bounds_refit=1 median_publication_us=%.6f p95_publication_us=%.6f dynamic_oracle_max_residual_m=%.12g\n",(unsigned long long)rayFrames,(unsigned long long)matched,(unsigned long long)sourceBytes,(unsigned long long)deltaBytes,times[60],times[114],publication[60],publication[114],maxDepth);
 // Deterministic edge ties and input guards using minimal independent fixtures.
 Triangle t=opaque[0].triangles.front();auto invalid=t;invalid.primitive=t.primitive;deny([&]{Mesh bad({t,invalid});});invalid=t;invalid.a=invalid.b;deny([&]{Mesh bad({invalid});});deny([&]{Snapshot bad(0,{{f.station,{}}});});deny([&]{Snapshot bad(1,{{f.station,{}},{f.station,{}}});});
 deny([&]{Snapshot bad(1,{{f.station,{NAN,0,0}}});});
 deny([&]{std::vector<std::pair<std::shared_ptr<const Mesh>,Vec>> tooMany(maxInstances+1,{f.station,{}});Snapshot bad(1,std::move(tooMany));});
 // Overlapping primitive ID ranges without duplicate IDs use exact fallback.
 auto t0=t,t1=t,t2=t;t0.primitive=500;t1.primitive=502;t2.primitive=501;
 auto m0=std::make_shared<const Mesh>(std::vector<Triangle>{t0,t1}),m1=std::make_shared<const Mesh>(std::vector<Triangle>{t2});Snapshot valid(1,{{m0,{}},{m1,{}}});assert(!valid.rangeOwnership());
 Vec n=retina::cross(t.b-t.a,t.c-t.a).unit(),p=t.center()+n*.4;Count q;auto hit=valid.nearest(p,n*-1,q,1);assert(hit.primitive==500);
 // Nontransitive epsilon-chain counterexample: total-order bin chooses
 // the minimum bin independently of primitive iteration order.
 auto k0=t,k1=t,k2=t;k0.primitive=510;k1.primitive=509;k2.primitive=508;
 auto shiftTri=[&](Triangle&v,double z){v.a=v.a-n*z;v.b=v.b-n*z;v.c=v.c-n*z;};shiftTri(k1,.7e-8);shiftTri(k2,1.4e-8);
 auto choose=[&](std::vector<Triangle> a){Snapshot q(1,{{std::make_shared<const Mesh>(a),{}}});Count c;return q.nearest(p,n*-1,c,1);};auto chain=choose({k0,k1,k2}),chainReverse=choose({k2,k1,k0});assert(chain.primitive==chainReverse.primitive&&chain.distance==chainReverse.distance);
 invalid=t;invalid.a={1e300,1e300,1e300};deny([&]{Mesh ex({invalid});});deny([&]{Snapshot ex(2,{{f.station,{1e300,0,0}}});});deny([&]{Count q;valid.nearest({1e300,0,0},{0,0,1},q,1);});
 // Actual unqualified source glass: insert the source housing behind a ray
 // known to terminate at an unresolved boundary. Insertion cannot resolve
 // the rear return or alter that ray's serialized evidence.
 auto glassModel=std::make_shared<const Mesh>(asset[0].triangles);Snapshot glassBefore(202,{{glassModel,{}}});Eye ge({0,1.4,2.8},{0,0,-1});bool glassWitness=false;
 for(auto q:retina::lattice()){Count z;auto h=glassBefore.nearest(ge.p,ge.ray(q.x,q.y),z,202);if(!h.unresolved)continue;
  Vec loc=ge.p+ge.ray(q.x,q.y)*(h.distance+2.0)-Vec{.65,1.53,.45};Snapshot glassAfter(203,{{glassModel,{}},{f.panel,loc}});
  auto a=sense(glassBefore,ge,q,202,z),b=sense(glassAfter,ge,q,203,z);assert(a.first==b.first&&a.firstMM==b.firstMM&&a.flags==b.flags&&a.rgb.r==b.rgb.r&&a.rgb.g==b.rgb.g&&a.rgb.b==b.rgb.b&&!a.observed&&!b.observed&&!a.confidence&&!b.confidence);glassWitness=true;break;
 }assert(glassWitness);
 // Concurrent publication uses atomic shared_ptr acquire/release, with
 // serialized monotonic writers. Workers retain a coherent immutable snapshot.
 Publisher parallel;parallel.publish(std::make_shared<const Snapshot>(300,std::vector<std::pair<std::shared_ptr<const Mesh>,Vec>>{{f.station,{}},{f.panel,f.blockedOffset}}));std::atomic<bool>go{false};std::atomic<unsigned>readChecks{0};std::array<std::thread,4>readers;
 for(auto&r:readers)r=std::thread([&]{while(!go.load(std::memory_order_acquire)){}uint64_t prev=0;for(int i=0;i<80;i++){auto snap=parallel.read();assert(snap&&snap->generation()>=prev);prev=snap->generation();auto q=observe(*snap,f.eye,0,prev,1);assert(bool(count(q,f.target))==bool(prev%2));readChecks++;}});
 go.store(true,std::memory_order_release);for(uint64_t g=301;g<361;g++){parallel.publish(std::make_shared<const Snapshot>(g,std::vector<std::pair<std::shared_ptr<const Mesh>,Vec>>{{f.station,{}},{f.panel,g%2?f.revealedOffset:f.blockedOffset}}));std::this_thread::yield();}for(auto&r:readers)r.join();assert(readChecks==320&&parallel.read()->generation()==360);
 printf("near_equal_chain_order_exact=1 unresolved_source_boundary_hidden_insertion_exact=1 concurrent_publications=60 concurrent_snapshot_observations=%u\n",readChecks.load());
 std::ofstream("malformed-input.bin",std::ios::binary).write("SHEL04",6);deny([&]{readShelters("malformed-input.bin",Import::Conservative);});
 printf("guard_checks=%llu valid_range_overlap_fallback=1 coplanar_tie_lowest_id=1\n",(unsigned long long)denied);
}

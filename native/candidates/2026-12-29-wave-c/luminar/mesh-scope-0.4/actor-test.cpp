#include "actor-scope.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <sys/mman.h>
using namespace meshscope;
static bool eq(const Hit&a,const Hit&b){return a.code==b.code&&a.id==b.id&&std::abs(a.t-b.t)<1e-9;}
static Hit reference(const Scope&s,const ActorSnapshot&snap,V a,V b,uint64_t ex=0){
 auto h=s.trace(a,b,ex);V d=b-a;double eps=std::min(.02,1e-4/len(d));
 for(auto&actor:snap.actors())for(uint32_t i=0;i<actor.model->tri.size();i++){auto&t=actor.model->tri[i];uint64_t id=(uint64_t(actor.p.actor)<<32)|t.id;if(id==ex)continue;
 V p=actor.world(t.a),e=actor.world(t.b)-p,f=actor.world(t.c)-p,n=cross(e,f);double dn=dot(n,d);if(std::abs(dn)<1e-14)continue;
 double q=dot(n,p-a)/dn;if(q<=eps||q>=1||q>h.t+1e-12)continue;V v=a+d*q-p;double aa=dot(e,e),ab=dot(e,f),bb=dot(f,f),av=dot(e,v),bv=dot(f,v),det=aa*bb-ab*ab;
 double x=(bb*av-ab*bv)/det,y=(aa*bv-ab*av)/det;
 if(x>=0&&y>=0&&x+y<=1&&(h.id==0||q<h.t-1e-12||(std::abs(q-h.t)<=1e-12&&id<h.id)))h={Code::Hit,q,id,i};
 }return h;
}
template<class Fn>void reject(Fn f){bool ok=false;try{f();}catch(const std::invalid_argument&){ok=true;}assert(ok);}
int main(int argc,char**argv){
 assert(argc==3);auto model=loadNonGlassMini(argv[2]);auto wrong=trustedMiniDigest();wrong[0]^=1;bool untrusted=false;try{loadNonGlassMini(argv[2],wrong);}catch(const std::runtime_error&){untrusted=true;}assert(untrusted);auto raw=readScene(argv[1]);int fd=memfd_create("actors",0);assert(fd>=0);auto index=IndexedDirectory::cook(fd,raw,domain());auto root=index.root();auto manifest=index.manifest();index=IndexedDirectory::reopen(manifest,root);
 Box env{{-22,-1.8,-26},{30,24,6.3}},smaller{{-22,-1.8,-26},{24,24,2.5}};
 auto sm=index.load(fd,smaller,1,root,100,100000),big=index.load(fd,env,2,root,100,100000);const auto* immutable=big.scope.mesh.get();
 ActorPublisher pub;std::mt19937_64 rng(0x29121515);auto rand=[&](double a,double b){return a+(b-a)*double(rng()>>11)*0x1p-53;};
 size_t checks=0,hits=0,staticHits=0,crossHits=0,excludedChecks=0;std::shared_ptr<const ActorSnapshot> old;
 std::vector<std::pair<V,V>> prev;std::vector<Hit> prevHits;
 for(int k=0;k<5;k++){double z=1.8+k,angle=.27*k;uint64_t tick=k+1;
 auto state=std::make_shared<const ActorSnapshot>(tick,domain(),std::vector<uint32_t>{3},std::vector<Pose>{{3,{11,0,z},angle,tick}},model,1);pub.publish(state);auto&act=state->actors()[0];bool crosses=!env.has(act.worldBounds.a)||!env.has(act.worldBounds.b);
 for(int i=0;i<120;i++){V a{11+rand(-4,4),rand(.15,1.8),std::min(6.29,z+rand(-2.7,2.7))},b{11+rand(-4,4),rand(.15,1.8),std::min(6.29,z+rand(-2.7,2.7))};
 if(len(b-a)<1e-6){i--;continue;}auto h=state->trace(big.scope,a,b,tick);auto ref=reference(big.scope,*state,a,b);assert(eq(h.hit,ref));++checks;
 // The independent static indexed window returns identical nearest segment to the
 // previous smaller window for every wholly-contained segment, with same actor state.
 if(smaller.has(a)&&smaller.has(b)){assert(eq(h.hit,state->trace(sm.scope,a,b,tick).hit));}
 if(h.actor){++hits;if(crosses)++crossHits;auto excluded=state->trace(big.scope,a,b,tick,h.hit.id);assert(eq(excluded.hit,reference(big.scope,*state,a,b,h.hit.id)));++excludedChecks;}
 else if(h.hit.code==Code::Hit)++staticHits;
 if(k==0){prev.emplace_back(a,b);prevHits.push_back(h.hit);}
 }
 if(k==0)old=state;
 assert(state->trace(big.scope,{11,1,0},{11,1,6.4},tick).hit.code==Code::OutsideScope);
 assert(state->trace(big.scope,{11,1,0},{11,1,1},tick+1).hit.code==Code::Invalid);
 assert(state->trace(big.scope,{11,1,0},{11,1,0},tick).hit.code==Code::Invalid);
 }
 for(size_t i=0;i<prev.size();i++)assert(eq(old->trace(big.scope,prev[i].first,prev[i].second,1).hit,prevHits[i]));
 reject([&]{pub.publish(old);});reject([&]{ActorSnapshot(6,domain(),{3},{},model,1);});reject([&]{ActorSnapshot(6,domain(),{3},{{4,{0,0,0},0,6}},model,1);});
 reject([&]{ActorSnapshot(6,domain(),{3,3},{{3,{0,0,0},0,6},{3,{0,0,0},0,6}},model,2);});reject([&]{ActorSnapshot(6,domain(),{3},{{3,{0,0,0},0,5}},model,1);});
 reject([&]{ActorSnapshot(6,domain(),{3},{{3,{0,0,0},0,6}},model,0);});reject([&]{ActorSnapshot(6,domain(),{3},{{3,{0,0,0},NAN,6}},model,1);});
 auto narrow=ActorSnapshot(6,{{10,0,0},{12,2,1}},{},{},model,1);assert(narrow.trace(big.scope,{11,1,0},{11,1,2},6).hit.code==Code::OutsideScope);
 auto tie=ActorSnapshot(6,domain(),{8,3},{{8,{11,0,3},0,6},{3,{11,0,3},0,6}},model,2);unsigned ties=0;
 for(int i=0;i<24;i++){V a{11+rand(-3,3),rand(.3,1.1),.5},b{11+rand(-3,3),rand(.3,1.1),5.9};auto h=tie.trace(big.scope,a,b,6);assert(eq(h.hit,reference(big.scope,tie,a,b)));if(h.actor){assert(h.actor==3);++ties;}}
 assert(hits>0&&crossHits>0&&ties>0&&index.root()==root&&index.manifest()==manifest&&big.scope.mesh.get()==immutable);
 printf("local_mini_triangles=%zu rejected_degenerate=%zu model_allocation=%zu static_windows=2 static_payload_reads=%llu actor_generations=5 world_plane_reference_queries=%zu actor_hits=%zu static_hits=%zu crosses_current_envelope_hits=%zu excluded_actor_queries=%zu equal_pose_tie_hits=%u old_snapshot_replay=%zu stable_index_and_mesh=yes source_digest_rejected=yes stale_unknown_incomplete_invalid_budget_rejected=yes\n",model->tri.size(),model->rejected,model->bytes(),(unsigned long long)(sm.payloadRead+big.payloadRead),checks,hits,staticHits,crossHits,excludedChecks,ties,prev.size());
 close(fd);
}

#include "render-piccadilly.hpp"
#include "scene.hpp"
#include "indexed-scope.hpp"
#include "actor-scope.hpp"
#include "streamed-scope.hpp"
#include <sys/mman.h>
#include <cassert>
#include <memory>
#include <cstdio>
#include <numeric>
#include <chrono>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
namespace opt {
using namespace meshscope;
#include "lamp-source.hpp"
inline meshscope::V dv(::V p){return{p.x,p.y,p.z};}
inline ::V vv(meshscope::V p){return{float(p.x),float(p.y),float(p.z)};}
inline meshscope::V rgb(meshscope::Tri t){return{std::pow(t.r/255.,2.2),std::pow(t.g/255.,2.2),std::pow(t.bcolor/255.,2.2)};}
inline meshscope::V mul(meshscope::V a,meshscope::V b){return{a.x*b.x,a.y*b.y,a.z*b.z};}
struct Direct {meshscope::V irradiance{};unsigned rear=0,blockedActor=0;};
struct Adapter {
 Scope scope;Camera camera;std::shared_ptr<const ActorSnapshot> actors;uint64_t poseGeneration;std::vector<uint8_t> raster;bool clipped=false;
 std::vector<Direct> incident;
 struct Stats{uint64_t writes=0,rearSource=0,rearReflection=0,hit=0,unknown=0,actorDirect=0,actorReflection=0,rearActorReflection=0;};mutable std::array<Stats,1440> bands{};
 Adapter(Scope s,Camera c,std::shared_ptr<const ActorSnapshot> actor={},uint64_t expected=0):scope(std::move(s)),camera(c),actors(std::move(actor)),poseGeneration(expected),raster(rasterPlan(*scope.mesh,c)){if((actors&&actors->tick()!=poseGeneration)||(!actors&&poseGeneration))throw std::invalid_argument("native pose generation rejected");}
 bool admits(meshscope::V q)const{auto v=q-camera.eye;double f=dot(v,camera.forward);return f>.1&&std::abs(dot(v,camera.right))<=f*camera.xTan&&std::abs(dot(v,camera.up))<=f*camera.yTan;}
 void prepare(bool neg){
  clipped=neg;bands={};incident.assign(scope.mesh->tri.size(),{});
  for(size_t i=0;i<scope.mesh->tri.size();i++){if(!raster[i])continue;auto&t=scope.mesh->tri[i];meshscope::V P=t.centre(),n=norm(cross(t.b-t.a,t.c-t.a));if(dot(n,camera.eye-P)<0)n=n*(-1);auto from=P+n*.003;
   for(unsigned j=0;j<16;j++){meshscope::V light=lampPos[j]+lampAxis[j]*.1;if(neg&&!admits(light))continue;meshscope::V d=light-P;double d2=dot(d,d);if(d2<.04)continue;auto direction=norm(d);double cosr=std::max(0.,dot(n,direction)),coss=std::max(0.,dot(lampAxis[j],direction*(-1)));if(cosr*coss<1e-8)continue;
    auto hit=scope.trace(from,light,t.id,neg?&raster:nullptr);if(hit.code!=Code::ClearSegment)continue;
    if(actors){auto ah=actors->trace(scope,from,light,poseGeneration,t.id);if(ah.hit.code!=Code::ClearSegment){if(ah.actor)++incident[i].blockedActor;continue;}}
    incident[i].irradiance=incident[i].irradiance+lampRGB[j]*(1800*cosr*coss/d2);
    incident[i].rear+=dot(light-camera.eye,camera.forward)<0;
   }
  }
 }
 static ::V query(const void* opaque,::V world,::V eye,int id,::V base,float rough,float ao,int band){
  auto&a=*static_cast<const Adapter*>(opaque);auto&st=a.bands[band];++st.writes;assert(id>=0&&size_t(id)<a.scope.mesh->tri.size());
  auto&t=a.scope.mesh->tri[id];auto p=dv(world);auto n=norm(cross(t.b-t.a,t.c-t.a)),dir=norm(p-dv(eye));if(dot(n,dir)>0)n=n*(-1);
  auto d=a.incident[id];st.rearSource+=d.rear>0;st.actorDirect+=d.blockedActor>0;
  meshscope::V material{Frame::dltLinear(base.x),Frame::dltLinear(base.y),Frame::dltLinear(base.z)};
  // One energy-bounded diagnostic split; direct source handled once, no duplicate legacy term.
  double fresnel=.04+.96*std::pow(1-std::clamp(-dot(n,dir),0.,1.),5);
  double share=std::min(.45,fresnel*(.30+.70*(1-rough)));
  auto incoming=d.irradiance+meshscope::V{.15,.18,.22}*ao;
  auto L=mul(material,incoming)*(1-share);
  auto from=p+n*.004,refl=norm(dir-n*(2*dot(dir,n)));double span=endInside(a.scope.box,from,refl,70);
  if(span>.02){Hit h;const meshscope::Tri* materialHit=nullptr;
   unsigned actor=0;if(a.actors){auto ah=a.actors->trace(a.scope,from,from+refl*span,a.poseGeneration,t.id);h=ah.hit;materialHit=ah.material;actor=ah.actor;}else{h=a.scope.trace(from,from+refl*span,t.id,a.clipped?&a.raster:nullptr);materialHit=h.code==Code::Hit?&a.scope.mesh->tri[h.index]:nullptr;}
   if(h.code==Code::Hit){++st.hit;auto&t2=*materialHit;auto q=from+refl*(span*h.t);bool rear=dot(q-a.camera.eye,a.camera.forward)<0;st.rearReflection+=rear;if(actor){++st.actorReflection;st.rearActorReflection+=rear;}auto c=rgb(t2);double intensity=!actor&&t2.role==77?.95:.45;L=L+c*(share*intensity);}
   else if(h.code==Code::OutsideScope||h.code==Code::Invalid)++st.unknown;
  }
  return {Frame::dltOutput(float(L.x)),Frame::dltOutput(float(L.y)),Frame::dltOutput(float(L.z))};
 }
 Stats stats()const{Stats t;for(auto b:bands){t.writes+=b.writes;t.rearSource+=b.rearSource;t.rearReflection+=b.rearReflection;t.hit+=b.hit;t.unknown+=b.unknown;t.actorDirect+=b.actorDirect;t.actorReflection+=b.actorReflection;t.rearActorReflection+=b.rearActorReflection;}return t;}
};
}
struct Result {std::vector<U> rgb;std::vector<float> depth;opt::Adapter::Stats stats;size_t tris;};
static bool offscreen(meshscope::Box b,const meshscope::Camera&c){
 using namespace meshscope;for(int k=0;k<5;k++){int bad=0;for(int i=0;i<8;i++){auto v=meshscope::V{i&1?b.a.x:b.b.x,i&2?b.a.y:b.b.y,i&4?b.a.z:b.b.z}-c.eye;double f=dot(v,c.forward),r=dot(v,c.right),u=dot(v,c.up);double t=k==0?f-.1:k==1?c.xTan*f-r:k==2?c.xTan*f+r:k==3?c.yTan*f-u:c.yTan*f+u;bad+=t<0;}if(bad==8)return true;}return false;
}
int main(int argc,char**argv){
 assert(argc>=3);int requested=2;auto model=meshscope::loadNonGlassMini(argv[2]);meshscope::ActorPublisher pub;
 auto raw=meshscope::readScene(argv[1]);int fd=memfd_create("luminar-native-window",0);assert(fd>=0);
 auto index=meshscope::IndexedDirectory::cook(fd,raw,meshscope::domain());auto root=index.root();auto manifest=index.manifest();index=meshscope::IndexedDirectory::reopen(manifest,root);
 for(int view=requested==2?0:requested;view<=(requested==2?1:requested);view++){
 meshscope::Box box=view==0?meshscope::Box{{-22,-1.8,-26},{24,24,2.5}}:meshscope::Box{{-22,-1.8,-26},{30,24,6.3}};
 double angle=(view==0?5:7)*3.141592653589793/4.;meshscope::Camera c{view==0?meshscope::V{0,4.5,0}:meshscope::V{6,4.5,.5},{std::cos(angle),0,std::sin(angle)},{-std::sin(angle),0,std::cos(angle)},{0,1,0},.95,.95*9/16};
 for(unsigned i=0;i<16;i++)assert(box.has(opt::lampPos[i]+opt::lampAxis[i]*.1));assert(box.has(c.eye));
 auto idx=index.load(fd,box,2+view,root,100,100000);
 // Old source-sequential, same exact bounded optical window reference.
 std::ifstream s0(argv[1],std::ios::binary);meshscope::StreamDirectory old(s0,meshscope::domain());std::ifstream s1(argv[1],std::ios::binary);auto seq=old.load(s1,box,2+view,100,100000);
 assert(idx.scope.mesh->tri.size()<=seq.mesh->tri.size());
 for(size_t i=0;i<idx.records.size();i++)assert(idx.records[i].sourceIndex+1==idx.scope.mesh->tri[i].id&&memcmp(&idx.records[i].raw,&raw[idx.records[i].sourceIndex],sizeof(meshscope::Record))==0);
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->texmatBank.enabled());
 f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->brixtonEmission.assign(f->image.size(),0);f->fogRamp=0;f->focus=f->width/(2*c.xTan);f->eye=opt::vv(c.eye);f->forward=opt::vv(c.forward);f->right=opt::vv(c.right);f->up=opt::vv(c.up);f->dltMode=4;
 meshscope::Box clip{{box.a.x+.02,box.a.y+.02,box.a.z+.02},{box.b.x-.02,box.b.y-.02,box.b.z-.02}};
 auto draw=[&](meshscope::Scope scope,bool indexed,std::shared_ptr<const meshscope::ActorSnapshot> actor={},uint64_t expected=0){
  opt::Adapter a(scope,c,std::move(actor),expected);auto mesh=scope.mesh;
  for(size_t i=0;i<mesh->tri.size();i++){auto&t=mesh->tri[i];if(!clip.has(t.a)||!clip.has(t.b)||!clip.has(t.c))a.raster[i]=0;}
  struct RestoreOptics {Frame& f;decltype(Frame::meshScopeOptics) hook;decltype(Frame::meshScopeOpticsState) state;~RestoreOptics(){f.meshScopeOptics=hook;f.meshScopeOpticsState=state;}} restore{*f,f->meshScopeOptics,f->meshScopeOpticsState};
  f->meshScopeOptics=&opt::Adapter::query;f->meshScopeOpticsState=&a;f->dltReceivers.resize(mesh->tri.size());a.prepare(false);
  f->image.assign(f->width*f->height,pack(V{19,23,31}));f->depth.assign(f->image.size(),0);f->tris.clear();for(auto&b:f->bins)b.clear();f->texmatShaded.fill(0);f->dltPixels.fill(0);
  for(size_t i=0;i<mesh->tri.size();i++){
   if(!a.raster[i])continue;auto&t=mesh->tri[i];auto&tr=indexed?idx.records[i].raw:raw[t.id-1];auto p=[&](int j){auto&v=tr.p[j];return Point{f->camera({v.x,v.y,v.z}),v.u,v.v,V{1,1,1}};};V col{float(tr.r),float(tr.g),float(tr.b)};
   if(tr.role==77){auto q=[&](int j){auto c=p(j);c.l=col;return c;};f->tri(q(0),q(1),q(2),Frame::SOLID,.03f);}else f->tri(p(0),p(1),p(2),Frame::DIESEL_FIRST+tr.role-66,.03f,int(i),col);
  }
  f->raster();return Result{f->image,f->depth,a.stats(),f->tris.size()};
 };
 auto ref=draw(seq,false),candidate=draw(idx.scope,true),again=draw(idx.scope,true);
 assert(ref.rgb==candidate.rgb&&ref.depth==candidate.depth&&candidate.rgb==again.rgb&&candidate.depth==again.depth&&ref.tris==candidate.tris&&ref.stats.writes==candidate.stats.writes&&ref.stats.rearSource==candidate.stats.rearSource&&ref.stats.rearReflection==candidate.stats.rearReflection&&ref.stats.hit==candidate.stats.hit&&candidate.stats.unknown==0);
 fprintf(stderr,"view=%d active=%zu coarse_active=%zu chunks=%zu payload_read=%llu triangles=%zu native_writes=%llu rear_source_writes=%llu rear_reflection_writes=%llu all_16_sources_in_optical_envelope=yes primary_boundary_clipped=yes sequential/indexed_rgb_depth_exact=yes repeat_exact=yes\n",view,idx.records.size(),seq.mesh->tri.size(),idx.chunksRead,(unsigned long long)idx.payloadRead,candidate.tris,(unsigned long long)candidate.stats.writes,(unsigned long long)candidate.stats.rearSource,(unsigned long long)candidate.stats.rearReflection);
 auto pose=view==0?meshscope::V{2,0,-10}:meshscope::V{11,0,6};
 auto moved=view==0?meshscope::V{2,0,5}:meshscope::V{11,0,10};
 uint64_t tick=1+view*3;
 auto empty=std::make_shared<const meshscope::ActorSnapshot>(tick,meshscope::domain(),std::vector<uint32_t>{},std::vector<meshscope::Pose>{},model,1);pub.publish(empty);
 auto emptyFrame=draw(idx.scope,true,pub.active,tick);assert(emptyFrame.rgb==candidate.rgb&&emptyFrame.depth==candidate.depth);
 auto near=std::make_shared<const meshscope::ActorSnapshot>(tick+1,meshscope::domain(),std::vector<uint32_t>{1},std::vector<meshscope::Pose>{{1,pose,0,tick+1}},model,1);pub.publish(near);
 auto&actor=near->actors()[0];assert(offscreen(actor.worldBounds,c));assert(actor.worldBounds.overlaps(box));
 bool straddles=!box.has(actor.worldBounds.a)||!box.has(actor.worldBounds.b);
 auto on=draw(idx.scope,true,pub.active,tick+1);
 auto far=std::make_shared<const meshscope::ActorSnapshot>(tick+2,meshscope::domain(),std::vector<uint32_t>{1},std::vector<meshscope::Pose>{{1,moved,0,tick+2}},model,1);pub.publish(far);assert(!far->actors()[0].worldBounds.overlaps(box)&&offscreen(far->actors()[0].worldBounds,c));
 auto offAgain=draw(idx.scope,true,pub.active,tick+2),replayed=draw(idx.scope,true,near,tick+1);
 assert(on.rgb==replayed.rgb&&on.depth==replayed.depth&&offAgain.rgb==candidate.rgb&&offAgain.depth==candidate.depth);
 assert(on.depth==candidate.depth&&on.tris==candidate.tris&&on.stats.writes==candidate.stats.writes);
 size_t changed=0,background=0;for(size_t i=0;i<on.rgb.size();i++)if(on.rgb[i]!=candidate.rgb[i]){++changed;background+=on.depth[i]==0;}
 assert(changed>0&&background==0&&on.stats.unknown==0);
 assert((view==0&&on.stats.actorDirect>0)||(view==1&&on.stats.rearActorReflection>0&&straddles));
 assert(near->trace(idx.scope,c.eye,c.eye+c.forward,far->tick()).hit.code==meshscope::Code::Invalid);
 bool staleDraw=false;try{auto invalid=draw(idx.scope,true,near,tick+2);}catch(const std::invalid_argument&){staleDraw=true;}assert(staleDraw);
 bool rejected=false;try{pub.publish(near);}catch(const std::invalid_argument&){rejected=true;}assert(rejected);
 assert(model==near->actors()[0].model&&model==far->actors()[0].model&&index.root()==root&&index.manifest()==manifest);
 fprintf(stderr,"actor_view=%d local_tris=%zu actor_pose=(%.1f,%.1f,%.1f) straddles_scope=%d actor_moved_outside=yes actor_primary_outside=yes changed_pixels=%zu background_changed=%zu direct_blocked_writes=%llu reflection_writes=%llu rear_reflection_writes=%llu depth_geometry_exact=yes empty_and_moved_exact=yes old_snapshot_replay_exact=yes stale_rejected=yes same_static_index_and_local_mesh=yes\n",view,model->tri.size(),pose.x,pose.y,pose.z,straddles,changed,background,(unsigned long long)on.stats.actorDirect,(unsigned long long)on.stats.actorReflection,(unsigned long long)on.stats.rearActorReflection);
 if(argc>3){for(auto&out:{&candidate,&on}){printf("P6\n%d %d\n255\n",f->width,f->height);for(auto px:out->rgb){unsigned char rgb[3]={(unsigned char)px,(unsigned char)(px>>8),(unsigned char)(px>>16)};fwrite(rgb,1,3,stdout);}fwrite(out->depth.data(),sizeof(float),out->depth.size(),stdout);}}
 }
 close(fd);
}

#include "render-leaf.hpp"
#include "canonical-build.hpp"
#include "leaf-shapes.hpp"
#include "compound.hpp"
#include <sys/resource.h>
#include <memory>
#include <set>
#include <iomanip>
#include <numeric>
#include <chrono>
#include <cassert>
#include "incremental-field.hpp"
#include <thread>
#include <atomic>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
#ifndef NATIVE_BATCH_LIMIT
#define NATIVE_BATCH_LIMIT 8192
#endif
constexpr size_t LIMIT_BATCH=NATIVE_BATCH_LIMIT;
static V vv(leaves::Vec p){return{p.x,p.y,p.z};}
static V vm(T::Vec3 p){return{p.x*.001f,p.y*.001f,p.z*.001f};}
static V vu(T::Vec3 p){return{p.x*1e-6f,p.y*1e-6f,p.z*1e-6f};}
struct Stat{uint64_t evaluated=0,coarseRejected=0,groupsTested=0,groupsRejected=0;uint64_t compoundLeaves=0,compoundLeaflets=0,compoundLamina=0,compoundStem=0;float compoundAttach=0;uint64_t resident=0,active=0,inside=0,culled=0,low=0,mid=0,high=0,pointWrites=0,leafTri=0,woodTri=0,submitted=0,flushes=0,woodyPaths=0,woodCull=0,woodRibbon=0,pixels=0,tex=0,leafColour=0,leafTransmission=0;size_t scratch=0;};
struct Stream{
 struct Stem{C::CubicBranch b;uint16_t ti,ordinal;float arc;};std::vector<Stem> stemCache;
 Frame &f;Stat k;std::vector<teef_luminar::Projection> localLights;std::vector<float> substrateDepth;const V sun={-45,85,110};uint32_t tick=0;
 struct Group {size_t begin,end;uint64_t active;V lo,hi;};
 std::vector<Group> groups;const State* carrier=nullptr;bool groupCull=false;
 uint64_t generation=0,fieldGeneration=0,fieldHash=0,fieldBuilds=0;uint32_t fieldTick=UINT32_MAX;
 double groupMs=0,fieldMs=0;
 bool incrementalMode=false,parallelGeometry=false,parallelQuant=false,visibilityEarly=false,reusePose=false;
 IncrementalField inc;
 struct LeafInvariant {V p;float cy,sy,phase,pitch,area;};
 struct WoodInvariant {V a,b;float radius;bool first;};
 struct LeafEval {V p;float area;};
 struct Pose {V p,axis,edge,n;}; std::vector<Pose> pose;
 struct Ribbon {std::array<V,7> center;unsigned segments=0;};std::vector<Ribbon> ribbon;uint64_t ribbonHit=0,ribbonMiss=0,poseUsed=0;
 std::vector<LeafEval> evalBuffer;std::vector<IncrementalField::QuantEval> quantBuffer;
 std::vector<LeafInvariant> leafInvariant;
 std::vector<WoodInvariant> woodInvariant;
 uint64_t woodVersion=0,cacheWoodVersion=UINT64_MAX,cacheGeneration=0,fieldResets=0;
 double invariantMs=0,quantMs=0,prefixMs=0,hashMs=0,woodMs=0,leafMs=0,rasterMs=0,groundMs=0;
 uint64_t cacheBytes()const{return std::accumulate(f.localFields.begin(),f.localFields.end(),uint64_t(0),[](uint64_t a,const LocalCubeField& b){return a+b.bytes();})+inc.bytes(f.opticalField)+leafInvariant.capacity()*sizeof(LeafInvariant)+woodInvariant.capacity()*sizeof(WoodInvariant)+evalBuffer.capacity()*sizeof(LeafEval)+quantBuffer.capacity()*sizeof(IncrementalField::QuantEval)+pose.capacity()*sizeof(Pose)+ribbon.capacity()*sizeof(Ribbon);}
 static void extend(V& lo,V& hi,V p,float r){lo={std::min(lo.x,p.x-r),std::min(lo.y,p.y-r),std::min(lo.z,p.z-r)};hi={std::max(hi.x,p.x+r),std::max(hi.y,p.y+r),std::max(hi.z,p.z+r)};}
 void buildGroups(const State&s){
  auto begin=std::chrono::steady_clock::now();groups.clear();carrier=&s;generation++;
  for(size_t i=0;i<s.n();){size_t j=i;auto prefix=s.id[i]>>16;Group g{i,0,0,{1e30f,1e30f,1e30f},{-1e30f,-1e30f,-1e30f}};
   while(j<s.n()&&(s.id[j]>>16)==prefix){V p=vv(s.pos(j));float y=std::fabs(p.y);float r=s.size[j]*.001f*1.9f+.03f+(.002f*y+.0005f*y*y)*1.1f;extend(g.lo,g.hi,p,r);g.active+=(s.flags[j]&1)!=0;j++;}
   g.end=j;groups.push_back(g);i=j;
  }
  groupMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
 }
 bool groupOutside(const Group&g)const{
  V c=(g.lo+g.hi)*.5f-f.eye,h=(g.hi-g.lo)*.5f;
  auto support=[&](V n){return c.dot(n)+std::fabs(n.x)*h.x+std::fabs(n.y)*h.y+std::fabs(n.z)*h.z;};
  return support(f.forward)<.148f||support(f.right+f.forward*(f.cx/f.focus))<0||
    support(f.right*-1.f+f.forward*((f.width-f.cx)/f.focus))<0||
    support(f.up*-1.f+f.forward*(f.cy/f.focus))<0||
    support(f.up+f.forward*((f.height-f.cy)/f.focus))<0;
 }
 static float silhouetteArea(unsigned species,uint64_t id){
  if(species!=5){
   static const auto a=[](){std::array<float,5> r{};for(unsigned k=0;k<5;k++){const Shape& sh=fineShapes[k];for(unsigned j=0;j<sh.n;j++){auto& t=sh.tris[j];r[k]+=.5f*std::abs((t.v[1][0]-t.v[0][0])*(t.v[2][1]-t.v[0][1])-(t.v[1][1]-t.v[0][1])*(t.v[2][0]-t.v[0][0]));}}return r;}();
   return a[species];
  }
  // Projected planar compound leaflet silhouette derived from current compound emitter.
  static const float outline=[](){float a=0;for(unsigned j=1;j<35;j++)a+=(1.f-compound::outlineLeft[j]-compound::outlineLeft[j-1])/34.f;return a;}();
  unsigned n=compound::leaflets(id);float area=0;
  for(unsigned j=0;j<n;j++){float r=std::abs(float(int(j)-int(n/2))/float(n/2));float jitter=.94f+.12f*float(T::mix(id^uint64_t(j+1)*9382317ull)&65535)/65535.f;float l=(1-.47f*r)*jitter;area+=outline*l*l*(.56f-.12f*r);}
  return area;
 }
 static uint64_t hashZeroSkip(const OpticalField& sh){
  constexpr uint64_t P=1099511628211ull;uint64_t P8=1;for(unsigned j=0;j<8;j++)P8*=P;
  uint64_t h=1469598103934665603ull;auto F=[&](uint64_t x){for(unsigned k=0;k<8;k++){h^=(x>>(8*k))&255;h*=P;}};
  F(sh.W);F(sh.H);F(sh.D);
  for(size_t i=0;i<sh.cells.size();i++)if(sh.cells[i]){F(i);auto p=sh.cells[i].get();size_t n=size_t(256)*sh.D;assert(n%4==0);
   for(size_t k=0;k<n;k+=4){uint64_t word;std::memcpy(&word,p+k,sizeof(word));if(!word){h*=P8;continue;}
    for(unsigned j=0;j<4;j++){h^=p[k+j]&255;h*=P;h^=p[k+j]>>8;h*=P;}
   }
  }return h;
 }
 void ensureIncremental(){
  auto begin=std::chrono::steady_clock::now();const State&s=*carrier;auto& sh=f.opticalField;
  invariantMs=0;quantMs=0;prefixMs=0;hashMs=0;
  if(cacheGeneration!=generation){
   V lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};for(auto&g:groups){extend(lo,hi,g.lo,0);extend(lo,hi,g.hi,0);}
   for(auto&st:stemCache){auto&b=st.b;V anchor=vv(s.trees[st.ti].anchor);for(auto p:{b.start_um,b.p1_um,b.p2_um,b.end_um}){V v=anchor+vu(p);float y=std::abs(v.y);extend(lo,hi,v,3.f*b.radius_um0*1e-6f+.03f+(.002f*y+.0005f*y*y)*1.1f);}}
   sh.init(sun,lo,hi);
   leafInvariant.resize(s.n());
   for(size_t i=0;i<s.n();i++){
    float yaw=2*pi*s.yaw[i]/65536.f,phase=2*pi*s.phase[i]/65536.f,pitch=(float(s.pitch[i])/65535.f-.5f)*pi,sz=s.size[i]*.001f;
    leafInvariant[i]={vv(s.pos(i)),cosf(yaw),sinf(yaw),phase,pitch,sz*sz*silhouetteArea(s.trees[s.tree[i]].species,s.id[i])};
   }
   if(cacheWoodVersion!=woodVersion){
    woodInvariant.clear();
    for(auto&st:stemCache){auto&b=st.b;V anchor=vv(s.trees[st.ti].anchor),a=anchor+vu(b.start_um);unsigned N=std::max(2u,unsigned(std::ceil((vu(b.end_um)-vu(b.start_um)).length()/.28f)));
     for(unsigned j=1;j<=N;j++){V c=anchor+vu(C::point_um(b,j*65535/N));float r=C::radius_um(b,uint16_t((j-.5f)*65535/N))*1e-6f;woodInvariant.push_back({a,c,r,j==1});a=c;}
    }cacheWoodVersion=woodVersion;
   }
   inc.reset(sh,s.n(),woodInvariant.size());fieldResets++;cacheGeneration=generation;
   invariantMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
  }
  if(reusePose)pose.resize(s.n());inc.begin(sh);auto qstart=std::chrono::steady_clock::now();V a{};
  auto evaluate=[&](size_t i)->LeafEval{
   const auto&v=leafInvariant[i];V p=sway(v.p,tick);float pitch=v.pitch,flutter=.014f*sinf(tick*.21f+v.phase);p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*sinf(tick*.14f+v.phase);
   V a={v.cy*cosf(pitch),sinf(pitch),v.sy*cosf(pitch)},e=cross(a,Y).normal();if(e.dot(e)<.1f)e={1,0,0};V n=cross(e,a).normal();if(reusePose)pose[i]={p,a,e,n};float area=v.area*std::abs(n.dot((sun-p).normal()));return {p,area};
  };
  std::atomic<size_t> ready{0};std::atomic<bool> failed{false};std::exception_ptr workerError;std::thread producer;struct Join{std::thread&t;~Join(){if(t.joinable())t.join();}}join{producer};
  if(parallelGeometry){
   if(parallelQuant)quantBuffer.resize(s.n());else evalBuffer.resize(s.n());
   producer=std::thread([&](){try{constexpr size_t block=4096;for(size_t begin=0;begin<s.n();begin+=block){size_t end=std::min(begin+block,s.n());for(size_t i=begin;i<end;i++)if(s.flags[i]&1){auto v=evaluate(i);if(parallelQuant)quantBuffer[i]=inc.quantPure(sh,v.p,v.area,.83f);else evalBuffer[i]=v;}ready.store(end,std::memory_order_release);}}catch(...){workerError=std::current_exception();failed.store(true,std::memory_order_release);}});
  }

  for(size_t i=0;i<woodInvariant.size();i++){
   const auto&w=woodInvariant[i];if(w.first)a=sway(w.a,tick);V c=sway(w.b,tick),axis=(c-a).normal(),p=(a+c)*.5f,ray=(sun-p).normal();float L=(c-a).length(),A=2*w.radius*L*sqrtf(std::max(0.f,1-sq(axis.dot(ray))));auto q=inc.quant(sh,p,A,5.f,false);inc.update(sh,inc.wood[i],q);a=c;
  }
  for(size_t i=0;i<s.n();i++){
   if(parallelGeometry&&(i%4096)==0){size_t end=std::min(i+4096,s.n());while(ready.load(std::memory_order_acquire)<end){if(failed.load(std::memory_order_acquire))std::rethrow_exception(workerError);std::this_thread::yield();}}
   if(!(s.flags[i]&1)){inc.update(sh,inc.leaf[i],{});continue;}
   IncrementalField::Q q;if(parallelQuant)q=inc.account(sh,quantBuffer[i],true);else{auto v=parallelGeometry?evalBuffer[i]:evaluate(i);q=inc.quant(sh,v.p,v.area,.83f,true);}inc.update(sh,inc.leaf[i],q);
  }
  if(producer.joinable())producer.join();if(failed.load(std::memory_order_acquire))std::rethrow_exception(workerError);
  quantMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-qstart).count();
  auto pstart=std::chrono::steady_clock::now();inc.finish(sh);prefixMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-pstart).count();
  uint64_t active=0;for(auto&g:groups)active+=g.active;
  assert(sh.nLeaf==active&&sh.nWood==woodInvariant.size()&&sh.overflows==0&&sh.bytes()<=OpticalField::maxBytes&&cacheBytes()<128ull*1024*1024);
  auto hstart=std::chrono::steady_clock::now();fieldHash=visibilityEarly?hashZeroSkip(sh):sh.hash();hashMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-hstart).count();
  fieldGeneration=generation;fieldTick=tick;fieldBuilds++;fieldMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
 }
 void setLocalEmitters(const std::vector<teef_luminar::Projection>& lights){
  if(lights.size()>2)throw std::length_error("local emitter limit");
  for(const auto&p:lights)if(!LocalCubeField::finite(p.source)||!std::isfinite(p.radius)||p.radius<=0||p.radius>24||p.source.y<=.5f||p.source.y>18)throw std::range_error("local emitter domain");
  localLights=lights;f.localEmitters=!lights.empty();std::vector<LocalCubeField>().swap(f.localFields);
  inc=IncrementalField{};f.opticalField=OpticalField{};std::vector<LeafInvariant>().swap(leafInvariant);std::vector<WoodInvariant>().swap(woodInvariant);std::vector<LeafEval>().swap(evalBuffer);std::vector<IncrementalField::QuantEval>().swap(quantBuffer);
  cacheGeneration=0;cacheWoodVersion=UINT64_MAX;fieldGeneration=0;fieldTick=UINT32_MAX;
 }
 void ensureLocalFields(){
  if(fieldGeneration==generation&&fieldTick==tick&&!f.localFields.empty())return;
  auto begin=std::chrono::steady_clock::now();const State&s=*carrier;
  // Rebuild at exact source, state generation and motion tick. No camera-dependent states.
  f.localFields.resize(localLights.size());for(size_t j=0;j<localLights.size();j++)f.localFields[j].init(localLights[j].source,localLights[j].radius);
  for(auto&st:stemCache){auto&b=st.b;V anchor=vv(s.trees[st.ti].anchor),a=sway(anchor+vu(b.start_um),tick);unsigned N=std::max(2u,unsigned(std::ceil((vu(b.end_um)-vu(b.start_um)).length()/.28f)));
   for(unsigned j=1;j<=N;j++){V c=sway(anchor+vu(C::point_um(b,j*65535/N)),tick),axis=(c-a).normal(),p=(a+c)*.5f;float L=(c-a).length(),r=C::radius_um(b,uint16_t((j-.5f)*65535/N))*1e-6f;
    for(auto& field:f.localFields){field.guard(p,L*.5f+r);V ray=(field.source-p).normal();float A=2*r*L*sqrtf(std::max(0.f,1-sq(axis.dot(ray))));field.splat(p,A,5.f,false);}a=c;
   }
  }
  if(reusePose)pose.resize(s.n());
  for(size_t i=0;i<s.n();i++)if(s.flags[i]&1){
   V p=sway(vv(s.pos(i)),tick);float yaw=2*pi*s.yaw[i]/65536.f,phase=2*pi*s.phase[i]/65536.f,pitch=(float(s.pitch[i])/65535.f-.5f)*pi;
   float flutter=.014f*sinf(tick*.21f+phase);p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*sinf(tick*.14f+phase);
   V a={cosf(yaw)*cosf(pitch),sinf(pitch),sinf(yaw)*cosf(pitch)},e=cross(a,Y).normal();if(e.dot(e)<.1f)e={1,0,0};V n=cross(e,a).normal();if(reusePose)pose[i]={p,a,e,n};
   float sz=s.size[i]*.001f,shapeArea=sz*sz*silhouetteArea(s.trees[s.tree[i]].species,s.id[i]);
   for(auto& field:f.localFields){field.guard(p,sz*1.1f);float area=shapeArea*std::abs(n.dot((field.source-p).normal()));field.splat(p,area,.83f,true);}
  }
  fieldHash=1469598103934665603ull;for(auto& field:f.localFields){field.finish();fieldHash=leaves::F(fieldHash,field.hash());}
  fieldGeneration=generation;fieldTick=tick;fieldBuilds++;fieldMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
 }
 void ensureField(){
  fieldMs=0;if(f.localEmitters&&f.useLuminar){ensureLocalFields();return;}if(!f.foliageOptics||!f.useLuminar)return;
  assert(carrier);if(fieldGeneration==generation&&fieldTick==tick)return;
  if(incrementalMode){ensureIncremental();return;}
  auto begin=std::chrono::steady_clock::now();const State&s=*carrier;V lo{1e30f,1e30f,1e30f},hi{-1e30f,-1e30f,-1e30f};uint64_t active=0;
  for(auto& g:groups){extend(lo,hi,g.lo,0);extend(lo,hi,g.hi,0);active+=g.active;}
  for(auto&st:stemCache){auto&b=st.b;V anchor=vv(s.trees[st.ti].anchor);for(auto p:{b.start_um,b.p1_um,b.p2_um,b.end_um}){V v=anchor+vu(p);float y=std::abs(v.y);extend(lo,hi,v,3.f*b.radius_um0*1e-6f+.03f+(.002f*y+.0005f*y*y)*1.1f);}}
  auto& sh=f.opticalField;sh.init(sun,lo,hi);
  for(auto&st:stemCache){auto&b=st.b;V anchor=vv(s.trees[st.ti].anchor);V a=sway(anchor+vu(b.start_um),tick);unsigned N=std::max(2u,unsigned(std::ceil((vu(b.end_um)-vu(b.start_um)).length()/.28f)));
   for(unsigned j=1;j<=N;j++){V c=sway(anchor+vu(C::point_um(b,j*65535/N)),tick),axis=(c-a).normal(),p=(a+c)*.5f,ray=(sun-p).normal();float L=(c-a).length(),r=C::radius_um(b,uint16_t((j-.5f)*65535/N))*1e-6f;float A=2*r*L*sqrtf(std::max(0.f,1-sq(axis.dot(ray))));sh.splat(p,A,5.f,false);a=c;}
  }
  for(size_t i=0;i<s.n();i++)if(s.flags[i]&1){
   V p=sway(vv(s.pos(i)),tick);float yaw=2*pi*s.yaw[i]/65536.f,phase=2*pi*s.phase[i]/65536.f,pitch=(float(s.pitch[i])/65535.f-.5f)*pi;
   float flutter=.014f*sinf(tick*.21f+phase);p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*sinf(tick*.14f+phase);
   V a={cosf(yaw)*cosf(pitch),sinf(pitch),sinf(yaw)*cosf(pitch)},e=cross(a,Y).normal();if(e.dot(e)<.1f)e={1,0,0};V n=cross(e,a).normal();float sz=s.size[i]*.001f,area=sz*sz*silhouetteArea(s.trees[s.tree[i]].species,s.id[i])*std::abs(n.dot((sun-p).normal()));sh.splat(p,area,.83f,true);
  }
  sh.finish();assert(sh.nLeaf==active&&sh.nWood>=stemCache.size()&&sh.overflows==0&&sh.bytes()<=OpticalField::maxBytes);
  fieldHash=sh.hash();fieldGeneration=generation;fieldTick=tick;fieldBuilds++;fieldMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
 }

 Stream(Frame&f):f(f){f.tris.reserve(LIMIT_BATCH+32);}
 void flush(){if(f.tris.empty())return;size_t s=f.tris.capacity()*sizeof(Tri);for(auto& b:f.bins)s+=b.capacity()*sizeof(int);k.scratch=std::max(k.scratch,s);k.submitted+=f.tris.size();k.flushes++;auto rt=std::chrono::steady_clock::now();f.raster();rasterMs+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-rt).count();f.tris.clear();for(auto&b:f.bins)b.clear();}
 void bounded(){if(f.tris.size()>=LIMIT_BATCH)flush();}
 void tri(V a,V b,V c,float ua,float va,float ub,float vb,float uc,float vc,V tint,int tex,bool leaf){if(cross(b-a,c-a).length()<1e-10f)return;
  auto p=[&](V v,float x,float y){return Point{f.camera(v),x,y,tint};};
  f.tri(p(a,ua,va),p(b,ub,vb),p(c,uc,vc),tex,.03f);if(leaf)k.leafTri++;else k.woodTri++;bounded();}
 void reset(V eye,V look,float focal,uint32_t t,bool on){f.eye=eye;f.forward=(look-eye).normal();f.right=f.forward.side().normal();f.up=cross(f.right,f.forward).normal();f.focus=f.width*focal;tick=t;f.t=t/60.f;f.wet=0;f.fogRamp=0;f.useLuminar=on;f.regionalLights.clear();if(f.localEmitters)f.regionalLights=localLights;else f.regionalLights.push_back({sun,260.f});f.tris.clear();for(auto&b:f.bins)b.clear();f.texmatShaded.fill(0);f.leafColourSamples.fill(0);f.leafTransmissionSamples.fill(0);f.shadowQueries.fill(0);f.shadowAttenuated.fill(0);for(auto&a:f.localQueries)a.fill(0);for(auto&a:f.localAttenuated)a.fill(0);for(auto&a:f.localUnsupported)a.fill(0);for(auto&w:f.wheelSamples)w.fill(0);f.image.assign(f.width*f.height,pack(f.localEmitters?V{7,11,21}:V{166,195,215}));f.depth.assign(f.image.size(),0.f);k={};woodMs=leafMs=rasterMs=groundMs=0;ribbonHit=ribbonMiss=poseUsed=0;
    ensureField();auto groundStart=std::chrono::steady_clock::now();
    // Neutral inspection substrate only: actual root contact at y=0, not a park or surveyed level.
    f.face({-160,-.006f,-160},{-160,-.006f,160},{160,-.006f,160},{160,-.006f,-160},{139,157,110},Frame::SOLID);f.raster();f.tris.clear();for(auto&b:f.bins)b.clear();substrateDepth=f.depth;groundMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-groundStart).count();
 }
 static V sway(V p,uint32_t tick){return vv(leaves::Renderer::sway({p.x,p.y,p.z},tick));}
 void wood(const C::CubicBranch&b,const T::State&t,V anchor,unsigned ordinal,float baseArc,size_t stemIdx=SIZE_MAX){
   k.woodyPaths++;V a=vu(b.start_um)+anchor,z=vu(b.end_um)+anchor,cp=f.camera((a+z)*.5f);float chord=(z-a).length(),rad=b.radius_um0*1e-6f;
   if(!f.visible((a+z)*.5f,chord*.7f+rad,500)){k.woodCull++;return;}
   float d=max(.15f,cp.z),wp=f.focus*rad/d,lp=f.focus*chord/d;
   if(wp<.14f&&lp<.7f){k.woodCull++;return;}
   if(wp<.40f&&b.depth>=3){
     k.woodRibbon++;unsigned segments=std::clamp(unsigned(lp/4)+1u,1u,6u);
     const Ribbon* cached=nullptr;
     if(reusePose&&stemIdx<ribbon.size()){auto& r=ribbon[stemIdx];if(r.segments==segments)ribbonHit++;else{ribbonMiss++;r.segments=segments;r.center[0]=anchor+vu(b.start_um);for(unsigned j=1;j<=segments;j++)r.center[j]=anchor+vu(C::point_um(b,j*65535/segments));}cached=&r;}
     V a0=sway(cached?cached->center[0]:anchor+vu(b.start_um),tick);float axial=baseArc;
     for(unsigned j=1;j<=segments;j++){
       V a1=sway(cached?cached->center[j]:anchor+vu(C::point_um(b,j*65535/segments)),tick);V axis=(a1-a0).normal(),side=cross(axis,(f.eye-(a0+a1)*.5f).normal()).normal();float radius0=C::radius_um(b,(j-1)*65535/segments)*1e-6f,radius1=C::radius_um(b,j*65535/segments)*1e-6f;
       // Actual projected area, no forced one-pixel width; two-sided ribbon is far LOD only.
       float h=axial+(a1-a0).length(),v0=axial/.32f,v1=h/.32f;V tint=f.localEmitters?V{225,225,225}:V{225,225,225}*(.70f+.30f*std::abs(cross(side,axis).dot((sun-a0).normal())));
       int tex=Frame::DIESEL_FIRST+2*unsigned(t.species);
       tri(a0-side*radius0,a0+side*radius0,a1+side*radius1,0,v0,1,v0,1,v1,tint,tex,false);
       tri(a0-side*radius0,a1+side*radius1,a1-side*radius1,0,v0,1,v1,0,v1,tint,tex,false);axial=h;a0=a1;
     }return;
   }
   unsigned R=wp>8?16:wp>2?8:4,N=std::clamp(unsigned(lp/18)+1u,2u,20u);
   if(b.depth==0){R=wp>16?32:16;N=std::max(8u,N);}
   if(ordinal){R=4;N=std::min(N,4u);}
   unsigned mat=66+2*unsigned(t.species)+(b.depth<=1&&b.radius_mm>80);float repeat=(b.depth<=1&&b.radius_mm>80)?.43f:.32f;
   uint64_t r=T::mix(t.seed^b.id^uint64_t(ordinal)*0xa24baed4963ee407ull);float u0=(r&65535)/65536.f,v0=float(T::mix(t.seed)&65535)/65536.f;
   unsigned wraps=std::max(1u,unsigned(std::lround(2*pi*rad/repeat)));
   std::array<V,33> prev{},next{};std::array<float,21> axial{};axial[0]=baseArc;
   for(unsigned j=0;j<=N;j++){
     uint16_t at=uint16_t(j*65535/N);
     if(j)axial[j]=axial[j-1]+(vu(C::point_um(b,at))-vu(C::point_um(b,(j-1)*65535/N))).length();
     for(unsigned i=0;i<=R;i++)next[i]=sway(anchor+vu(C::surface_um(b,at,(i%R)*32/R)),tick);
     if(j)for(unsigned i=0;i<R;i++){
       float u=u0+float(i)*wraps/R,un=u0+float(i+1)*wraps/R,va=v0+axial[j-1]/repeat,vb=v0+axial[j]/repeat;
       V n=cross(prev[i+1]-prev[i],next[i+1]-prev[i]).normal(),c=(prev[i]+next[i+1])*.5f;
       V tint=f.localEmitters?V{255,255,255}:V{255,255,255}*(.55f+.45f*clamp(n.dot((sun-c).normal())));
       float tt=(j-.5f)/N,aa=(i+.5f)/R,da=std::abs(aa-b.scar_azimuth/32.f);da=std::min(da,1-da);float dt=(tt-b.scar_fraction/65535.f)/.085f;float scar=std::exp(-(dt*dt+sq(da/.14f)))*b.scar_depth_permille/310.f;tint=tint*(1-.35f*scar);
       tri(prev[i],prev[i+1],next[i+1],u,va,un,va,un,vb,tint,Frame::DIESEL_FIRST+mat-66,false);tri(prev[i],next[i+1],next[i],u,va,un,vb,u,vb,tint,Frame::DIESEL_FIRST+mat-66,false);
     }
     if(j==0||j==N){V cap=sway(anchor+vu(C::point_um(b,at)),tick);for(unsigned i=0;i<R;i++)tri(cap,next[i],next[i+1],.5f,.5f,.5f+.45f*cosf(2*pi*i/R),.5f+.45f*sinf(2*pi*i/R),.5f+.45f*cosf(2*pi*(i+1)/R),.5f+.45f*sinf(2*pi*(i+1)/R),{140,140,140},Frame::DIESEL_FIRST+mat-66,false);}
     prev=next;
   }
 }
 void buildWood(const Grove&g){woodVersion++;stemCache.clear();stemCache.reserve(g.leaf.branch.size());
 for(size_t ti=0;ti<g.canonical.size();ti++){const auto&t=g.canonical[ti];auto bs=C::branches(t);std::array<float,T::MAX_BRANCH+1> arcs{};
   auto arc=[](const C::CubicBranch&b,uint16_t stop){V a=vu(b.start_um);float d=0;for(unsigned j=1;j<=12;j++){V q=vu(C::point_um(b,uint32_t(stop)*j/12));d+=(q-a).length();a=q;}return d;};
   std::array<int,T::MAX_BRANCH+1> by{};by.fill(-1);
   for(unsigned bi=0;bi<bs.size();bi++){auto& b=bs[bi];by[b.branch_index]=bi;if(!b.active)continue;if(b.parent_id){auto& par=bs.at(by.at(T::parent_index(b.branch_index)));arcs[b.branch_index]=arcs[par.branch_index]+arc(par,b.attach_q16);}
      stemCache.push_back({b,uint16_t(ti),0,arcs[b.branch_index]});
      if(b.leaf_slots)for(unsigned i=0;i<C::TWIGLETS;i++){auto w=C::twiglet(t,b,i);stemCache.push_back({w,uint16_t(ti),uint16_t(i+1),arcs[b.branch_index]+arc(b,w.attach_q16)});}
   }
 }assert(stemCache.size()==g.leaf.branch.size());if(reusePose){ribbon.clear();ribbon.resize(stemCache.size());}buildGroups(g.leaf);}
 void woodAll(const Grove&g){auto begin=std::chrono::steady_clock::now();assert(stemCache.size()==g.leaf.branch.size());for(auto&st:stemCache)wood(st.b,g.canonical.at(st.ti),vv(g.leaf.trees.at(st.ti).anchor),st.ordinal,st.arc,size_t(&st-stemCache.data()));flush();woodMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();}
 static std::array<float,2> outline(int j,unsigned species){auto p=leaves::Renderer::poly[j];float v=p[1],factor=1;
 switch(species){case 0:factor=1.18f+.34f*cosf(15*v);break;case 1:factor=1.12f-.25f*v;break;case 2:factor=1.02f+.29f*cosf(30*v);break;case 3:factor=.79f;break;case 4:factor=1.25f+.30f*cosf(17*v);break;case 5:factor=.72f+.2f*v;break;}p[0]*=factor;if(species==1&&j==0)p[1]=-.43f;return p;}
 void leavesAll(const State&s,int64_t filter=-1){auto begin=std::chrono::steady_clock::now();k.resident=s.n();
 size_t gi=0;
 for(size_t i=0;i<s.n();i++){
  if(groupCull&&filter<0&&gi<groups.size()&&i==groups[gi].begin){const auto& g=groups[gi++];k.groupsTested++;if(groupOutside(g)){k.groupsRejected++;k.active+=g.active;k.culled+=g.active;k.coarseRejected+=g.active;i=g.end-1;continue;}}
  if(!(s.flags[i]&1)||(filter>=0&&size_t(filter)!=i))continue;k.active++;k.evaluated++;
   V original=vv(s.pos(i)),p;float yaw=0,pitch=0;
   bool usePose=reusePose&&f.useLuminar&&fieldGeneration==generation&&fieldTick==tick&&pose.size()==s.n();
   if(usePose){p=pose[i].p;poseUsed++;}else{p=sway(original,tick);yaw=2*pi*s.yaw[i]/65536.f;float phase=2*pi*s.phase[i]/65536.f;pitch=(float(s.pitch[i])/65535.f-.5f)*pi;
   float flutter=.014f*sinf(tick*.21f+phase);p.y+=flutter;p.x+=flutter*.45f;pitch+=.14f*sinf(tick*.14f+phase);}
   V q=f.camera(p);float sz=s.size[i]*.001f,px=q.z>.148f?f.focus*sz/q.z:0;float sx=f.cx+q.x*f.focus/max(.148f,q.z),sy=f.cy+q.y*f.focus/max(.148f,q.z);
   float margin=s.trees[s.tree[i]].species==5&&px>=5?px*1.9f:px; if(q.z<.148f||sx<-margin||sx>f.width+margin||sy<-margin||sy>f.height+margin){k.culled++;continue;}k.inside++;
   unsigned species=s.trees[s.tree[i]].species,age=1; // full summer cohort, mature; age distinction remains available.
   int lx=0,ly=0;size_t lj=0;float lz=0;
   if(visibilityEarly&&px<1.5f){k.low++;lx=int(sx);ly=int(sy);if(lx<0||lx>=f.width||ly<0||ly>=f.height)continue;lj=ly*f.width+lx;lz=1/q.z;if(lz<=f.depth[lj])continue;}
   V axis,edge,bladeN;if(usePose){axis=pose[i].axis;edge=pose[i].edge;bladeN=pose[i].n;}else{axis={cosf(yaw)*cosf(pitch),sinf(pitch),sinf(yaw)*cosf(pitch)};edge=cross(axis,Y).normal();if(edge.dot(edge)<.1f)edge={1,0,0};bladeN=cross(edge,axis).normal();}
   V n=bladeN,view=(f.eye-p).normal(),light=f.localEmitters?V{}:(sun-p).normal();
   bool abaxial=n.dot(view)<0;if(abaxial)n=n*-1.f;unsigned page=78+species*4+age*2+unsigned(abaxial);float orient=.75f+.25f*leaves::un(s.id[i]+123);V tint=f.localEmitters?V{255,255,255}*orient:V{255,255,255}*(orient*(.46f+.54f*std::abs(n.dot(light))));
   if(px<1.5f){int y;size_t j;float z;if(visibilityEarly){y=ly;j=lj;z=lz;}else{k.low++;int x=int(sx);y=int(sy);if(x<0||x>=f.width||y<0||y>=f.height)continue;j=y*f.width+x;z=1/q.z;if(z<=f.depth[j])continue;}
      // Low LOD uses the same actual native TexMat/leaf optical evaluator at a mip-sized footprint, with native reciprocal depth.
      if(f.localEmitters){TexMatTerms basis{{},{},0,edge,axis};auto col=f.localSurface(tint,basis,p,n,page,.5f,.5f,64.f/max(px,.15f),y/Frame::lines,true);f.image[j]=f.scenePixel(pack(col));f.depth[j]=z;k.pointWrites++;continue;}
      V half=(view+light).normal();TexMatTerms mat{{light.dot(edge),light.dot(axis),light.dot(n)},{half.dot(edge),half.dot(axis),half.dot(n)},min(.78f,f.regionalLights.front().incident(p))};float T=f.foliageT(p,y/Frame::lines);tint=tint*(.48f+.52f*T);mat.direct*=T;auto col=f.leafSurface(tint,mat,page,.5f,.5f,64.f/max(px,.15f),y/Frame::lines,f.texmatActive());
      f.image[j]=f.scenePixel(pack(col));f.depth[j]=z;k.pointWrites++;continue;
   }
   auto point=[&](std::array<float,2> t){return p+edge*(t[0]*sz)+axis*(t[1]*sz)+bladeN*(std::abs(t[0])*.13f*sz);};
   auto uv=[](std::array<float,2> t){return std::array<float,2>{.5f+t[0],.5f+t[1]};};
   auto face=[&](std::array<float,2> a,std::array<float,2> b,std::array<float,2> c){auto u=uv(a),v=uv(b),w=uv(c);tri(point(a),point(b),point(c),clamp(u[0],.001f,.999f),clamp(u[1],.001f,.999f),clamp(v[0],.001f,.999f),clamp(v[1],.001f,.999f),clamp(w[0],.001f,.999f),clamp(w[1],.001f,.999f),tint,Frame::LEAF_FIRST+page-78,true);};
   if(px<5){k.mid++;std::array<float,2>a{0,-.49f},b{-.34f,0},c{0,.49f},d{.34f,0};face(a,b,c);face(a,c,d);}
   else{k.high++;
      if(species==5){
       uint32_t ti=s.tree[i],bi=uint16_t(s.id[i]>>16);auto br=std::lower_bound(s.branch.begin(),s.branch.end(),std::pair<uint32_t,uint32_t>{ti,bi},[](const leaves::Branch&a,auto key){return std::pair<uint32_t,uint32_t>{a.tree,a.branch}<key;});
       assert(br!=s.branch.end()&&br->tree==ti&&br->branch==bi&&br->slots);
       const auto& parent=stemCache.at(size_t(br-s.branch.begin())).b;unsigned gi=C::twig_group(parent,uint16_t(s.id[i]));auto tg=br+1+gi;assert(tg<s.branch.end()&&tg->twig==gi);
       const auto& twig=stemCache.at(size_t(tg-s.branch.begin())).b;uint16_t at=C::twig_leaf_t(parent,uint16_t(s.id[i]));V stem=sway(vv(s.trees[ti].anchor)+vu(C::point_um(twig,at)),tick);
       auto c=compound::emit(s.id[i],stem,p,axis,edge,bladeN,sz,px>=24,[&](V a,V b,V d,float ua,float va,float ub,float vb,float uc,float vc,bool lamina){tri(a,b,d,ua,va,ub,vb,uc,vc,lamina?tint:V{178,192,151},lamina?Frame::LEAF_FIRST+page-78:Frame::DIESEL_FIRST+10,lamina);});
       k.compoundLeaves++;k.compoundLeaflets+=c.leaflets;k.compoundLamina+=c.lamina;k.compoundStem+=c.stem;k.compoundAttach=std::max(k.compoundAttach,c.maxAttach);continue;
      }
      const Shape& sh=px>=24?fineShapes[species]:midShapes[species];for(unsigned j=0;j<sh.n;j++){auto& t=sh.tris[j];auto local=[&](int i){return std::array<float,2>{t.v[i][0]-.5f,t.v[i][1]-.5f};};face(local(0),local(1),local(2));}
      uint32_t ti=s.tree[i],bi=uint16_t(s.id[i]>>16);auto br=std::lower_bound(s.branch.begin(),s.branch.end(),std::pair<uint32_t,uint32_t>{ti,bi},[](const leaves::Branch&a,auto key){return std::pair<uint32_t,uint32_t>{a.tree,a.branch}<key;});
      if(br!=s.branch.end()&&br->tree==ti&&br->branch==bi){if(br->slots){unsigned gi=(uint16_t(s.id[i])-1u)*C::TWIGLETS/br->slots;auto tg=br+1+gi;assert(tg<s.branch.end()&&tg->twig==gi&&tg->tree==ti&&tg->branch==bi);br=tg;}
        V stem=sway(vv(leaves::branchclosest(*br,{original.x,original.y,original.z})),tick);static constexpr float petioleV[6]={-0.445f,-0.385f,-0.46f,-0.46f,-0.433f,-0.46f};V tip=p+axis*(petioleV[species]*sz),side=cross(tip-stem,f.eye-stem).normal()*max(.0006f,sz*.009f);
        int tex=Frame::DIESEL_FIRST+species*2;tri(stem-side,stem+side,tip+side,0,0,1,0,1,1,{190,188,165},tex,false);tri(stem-side,tip+side,tip-side,0,0,1,1,0,1,{190,188,165},tex,false);}
   }
 }flush();k.tex=f.texmatPixels();k.leafColour=f.leafColourPixels();k.leafTransmission=f.leafTransmissionPixels();k.pixels=0;for(size_t j=0;j<f.depth.size();j++)k.pixels+=f.depth[j]>substrateDepth[j]+1e-8f;assert(k.active==k.inside+k.culled&&k.active==k.evaluated+k.coarseRejected&&k.inside==k.low+k.mid+k.high);leafMs=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();
 }
 uint64_t hash()const{uint64_t h=1469598103934665603ull;for(auto p:f.image)h=leaves::F(h,p);return h;}
 void save(const std::string&name){std::ofstream o(name,std::ios::binary);o<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto q:f.image){char c[]={char(q),char(q>>8),char(q>>16)};o.write(c,3);}}
 void report(const char* view,bool on,double ms){std::cout<<view<<" luminar="<<on<<" resident="<<k.resident<<" active="<<k.active<<" inside="<<k.inside<<" culled="<<k.culled<<" low="<<k.low<<" mid="<<k.mid<<" high="<<k.high<<" lowDepthWrites="<<k.pointWrites<<" woodPaths="<<k.woodyPaths<<" woodCulled="<<k.woodCull<<" woodRibbon="<<k.woodRibbon<<" woodTri="<<k.woodTri<<" leafTri="<<k.leafTri<<" compoundLeaves="<<k.compoundLeaves<<" compoundLeaflets="<<k.compoundLeaflets<<" compoundLamina="<<k.compoundLamina<<" compoundStem="<<k.compoundStem<<" compoundAttachM="<<k.compoundAttach<<" nativeSubmitted="<<k.submitted<<" batches="<<k.flushes<<" peakScratch="<<k.scratch<<" depthPixels="<<k.pixels<<" texmatSamples="<<k.tex<<" leafColourSamples="<<k.leafColour<<" transmittedSamples="<<k.leafTransmission<<" frameHash="<<hash()<<" evaluated="<<k.evaluated<<" coarseRejected="<<k.coarseRejected<<" groupsTested="<<k.groupsTested<<" groupsRejected="<<k.groupsRejected<<" groupBytes="<<groups.capacity()*sizeof(Group)<<" groupMs="<<groupMs<<" shadowQueries="<<std::accumulate(f.shadowQueries.begin(),f.shadowQueries.end(),uint64_t(0))<<" shadowAttenuated="<<std::accumulate(f.shadowAttenuated.begin(),f.shadowAttenuated.end(),uint64_t(0))<<" fieldHash="<<fieldHash<<" fieldBuilds="<<fieldBuilds<<" fieldMs="<<fieldMs<<" fieldBytes="<<f.opticalField.bytes()<<" fieldW="<<f.opticalField.W<<" fieldH="<<f.opticalField.H<<" fieldD="<<f.opticalField.D<<" fieldQ="<<f.opticalField.q<<" fieldDZ="<<f.opticalField.dz<<" fieldTiles="<<f.opticalField.occupied<<" fieldTotalTiles="<<uint64_t(f.opticalField.TW)*f.opticalField.TH<<" opticalLeaves="<<f.opticalField.nLeaf<<" opticalWood="<<f.opticalField.nWood<<" opticalOverflow="<<f.opticalField.overflows<<" opticalSaturation="<<f.opticalField.saturations<<" depositedQ="<<f.opticalField.depositQ<<" storedQ="<<f.opticalField.storedQ<<" parallelQuant="<<parallelQuant<<" parallelGeometry="<<parallelGeometry<<" incremental="<<incrementalMode<<" cacheBytes="<<(incrementalMode?cacheBytes():0)<<" fieldResets="<<fieldResets<<" changedSplats="<<inc.changed<<" unchangedSplats="<<inc.unchanged<<" rawUpdates="<<inc.updates<<" touchedColumns="<<inc.touchedColumns<<" tileAllocated="<<inc.allocated<<" tileFreed="<<inc.freed<<" rawSaturatedCells="<<inc.saturatedCells<<" depositionSaturation="<<inc.depositSaturation<<" prefixSaturation="<<inc.prefixSaturation<<" invariantMs="<<invariantMs<<" quantMs="<<quantMs<<" prefixMs="<<prefixMs<<" hashMs="<<hashMs<<" ribbonHit="<<ribbonHit<<" ribbonMiss="<<ribbonMiss<<" poseUsed="<<poseUsed<<" woodMs="<<woodMs<<" leafMs="<<leafMs<<" rasterMs="<<rasterMs<<" groundMs="<<groundMs<<" ms="<<ms<<std::endl;}
};
// Rebuild only an affected tree's derived path list and living flags from the
// canonical persistent state. Leaf IDs/coordinates/cohort/phase are not compacted.
static size_t refreshDerivedTree(Grove&g,uint32_t ti){
 auto& s=g.leaf;auto&t=g.canonical.at(ti);auto bs=C::branches(t);std::array<int,T::MAX_BRANCH+1> by{};by.fill(-1);
 std::vector<leaves::Branch> replacement;V anchor=vv(s.trees.at(ti).anchor);
 auto vec=[&](T::Vec3 q){V p=anchor+vu(q);return leaves::Vec{p.x,p.y,p.z};};
 for(unsigned j=0;j<bs.size();j++){auto&b=bs[j];by[b.branch_index]=j;if(!b.active)continue;replacement.push_back({vec(b.start_um),vec(b.end_um),b.radius_um0*1e-6f,ti,b.branch_index,vec(b.p1_um),vec(b.p2_um),b.tip_um0*1e-6f,true,b.leaf_slots,255});
   if(b.leaf_slots)for(unsigned k=0;k<C::TWIGLETS;k++){auto w=C::twiglet(t,b,k);replacement.push_back({vec(w.start_um),vec(w.end_um),w.radius_um0*1e-6f,ti,b.branch_index,vec(w.p1_um),vec(w.p2_um),w.tip_um0*1e-6f,true,0,uint8_t(k)});}
 }
 auto l=std::lower_bound(s.branch.begin(),s.branch.end(),ti,[](const auto&b,uint32_t v){return b.tree<v;});auto r=std::upper_bound(l,s.branch.end(),ti,[](uint32_t v,const auto&b){return v<b.tree;});auto offset=l-s.branch.begin();s.branch.erase(l,r);s.branch.insert(s.branch.begin()+offset,replacement.begin(),replacement.end());
 size_t changed=0;auto i=std::lower_bound(s.id.begin(),s.id.end(),uint64_t(t.tree_id)<<32)-s.id.begin();for(;i<s.n()&&uint32_t(s.id[i]>>32)==t.tree_id;i++){
   auto& b=bs.at(by.at(uint16_t(s.id[i]>>16)));auto a=C::leaf(t,b,uint16_t(s.id[i]));assert(a.id==s.id[i]&&a.phase==s.phase[i]&&a.yaw==s.yaw[i]&&a.pitch==s.pitch[i]&&a.blade_mm==s.size[i]);bool living=a.living;changed+=s.flags[i]!=living;s.flags[i]=living;s.x[i]=a.position_um.x;s.y[i]=a.position_um.y;s.z[i]=a.position_um.z;
 }return changed;
}
int main(int argc,char**argv){try{
 size_t n=argc>1?std::stoull(argv[1]):500000;if(n>LIMIT){try{State s(n);return 2;}catch(const std::length_error&){std::cout<<"over-cap rejected\n";return 0;}}
 bool growthTest=argc>4&&std::string(argv[4])=="--growth";unsigned ageYears=growthTest?20:45;auto g=build(n,ageYears);auto&s=g.leaf;auto csum=s.checksum(),tsum=canonical_checksum(g);
 auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);f->barkCouponMode=true;f->loadBarkAlbedo(argv[2]);assert(f->loadLeafAtlas(argv[3]));f->useLuminar=true;assert(f->texmatActive());f->useCharacterShadows=false;f->tris.clear();f->tris.shrink_to_fit();Stream z(*f);std::string mode=argc>5?argv[5]:"baseline";assert(mode=="baseline"||mode=="cull"||mode=="optics"||mode=="incremental"||mode=="incremental2"||mode=="incremental3"||mode=="visibility4"||mode=="visibility5");z.groupCull=mode!="baseline";f->foliageOptics=mode=="optics"||mode=="incremental"||mode=="incremental2"||mode=="incremental3"||mode=="visibility4"||mode=="visibility5";z.incrementalMode=mode=="incremental"||mode=="incremental2"||mode=="incremental3"||mode=="visibility4"||mode=="visibility5";z.parallelGeometry=mode=="incremental2"||mode=="incremental3"||mode=="visibility4"||mode=="visibility5";z.parallelQuant=mode=="incremental3"||mode=="visibility4"||mode=="visibility5";z.visibilityEarly=mode=="visibility4"||mode=="visibility5";z.reusePose=mode=="visibility5";z.buildWood(g);
 auto run=[&](const char*label,V eye,V look,float focus,uint32_t t,bool on,bool save){auto start=std::chrono::steady_clock::now();z.reset(eye,look,focus,t,on);z.woodAll(g);z.leavesAll(s);auto ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count();z.report(label,on,ms);if(save)z.save(std::string(label)+(on?"-on.ppm":"-off.ppm"));assert(s.checksum()==csum&&canonical_checksum(g)==tsum);return z.hash();};
 std::cout<<"packed="<<s.capacity_bytes()<<" canonical_trees="<<g.canonical.size()<<" branch_cache="<<s.branch.size()<<" idsHash="<<csum<<" treeHash="<<tsum<<" texmatBankBytes="<<f->texmatBank.byteSize()<<" leafAtlasBytes="<<f->leafAtlasBytes()<<" cachedWoodBytes="<<z.stemCache.capacity()*sizeof(Stream::Stem)<<" substrateBytesBeforeFrame="<<z.substrateDepth.capacity()*sizeof(float)<<"\n";
 // Independent model-to-frustum fit for all canonical positions and wood endpoints; margin includes blade widths.
 V wideEye={0,50,180},wideLook={0,14,0};V wf=(wideLook-wideEye).normal(),wr=wf.side().normal(),wu=cross(wr,wf).normal();
 float maxX=0,maxY=0;auto measure=[&](V p,float r){V d=p-wideEye;float z=d.dot(wf)-r;assert(z>0);maxX=std::max(maxX,(fabsf(d.dot(wr))+r)/z);maxY=std::max(maxY,(fabsf(d.dot(wu))+r)/z);};
 for(size_t i=0;i<s.n();i++)measure(vv(s.pos(i)),s.size[i]*.001f+.30f);
 for(auto&b:s.branch){measure(vv(b.a),b.radius+.15f);measure(vv(b.b),b.tip+.15f);}
 float fit=std::min(.46f/maxX,.43f*f->height/f->width/maxY);
 std::cout<<"wideFocalOverWidth="<<fit<<" maxRx="<<maxX<<" maxRy="<<maxY<<"\n";
 // Full grove view, all active positions in frustum; counts enforced.
 auto h0=run("grove",wideEye,wideLook,fit,0,false,true);assert(z.k.inside==n);
 auto h1=run("grove",wideEye,wideLook,fit,0,true,true);assert(z.k.inside==n&&h0!=h1&&z.k.tex>0);
 auto h2=run("grove-repeat",wideEye,wideLook,fit,0,true,false);assert(h1==h2);
 V anchor=vv(s.trees[5].anchor);auto c0=run("close",anchor+V{13,10,18},anchor+V{0,13,0},.86f,10,false,true);
 auto c1=run("close",anchor+V{13,10,18},anchor+V{0,13,0},.86f,10,true,true);assert(c0!=c1&&z.k.high>0&&z.k.tex>0);
 auto c2=run("close-repeat",anchor+V{13,10,18},anchor+V{0,13,0},.86f,10,true,false);assert(c2==c1);
 V macro=vv(s.pos(127));auto m0=run("macro",macro+V{.53f,.24f,.58f},macro,.8f,10,false,true);auto m1=run("macro",macro+V{.53f,.24f,.58f},macro,.8f,10,true,true);assert(m0!=m1&&z.k.high>0);
 size_t sample=0;while(sample<s.n()&&s.trees[s.tree[sample]].species!=5)++sample;assert(sample<s.n());sample+=63;
 auto specimen=[&](bool on){V p0=vv(s.pos(sample));float yaw=2*pi*s.yaw[sample]/65536.f,pitch=(float(s.pitch[sample])/65535.f-.5f)*pi;V axis{cosf(yaw)*cosf(pitch),sinf(pitch),sinf(yaw)*cosf(pitch)},edge=cross(axis,Y).normal();if(edge.dot(edge)<.1f)edge={1,0,0};V normal=cross(edge,axis).normal();
 if(normal.dot(V{-45,85,110}-p0)<0)normal=normal*-1.f;z.reset(p0+normal*.85f-axis*.12f,p0+axis*.06f,.95f,0,on);
 uint32_t ti=s.tree[sample],bi=uint16_t(s.id[sample]>>16);auto br=std::lower_bound(s.branch.begin(),s.branch.end(),std::pair<uint32_t,uint32_t>{ti,bi},[](const leaves::Branch&a,auto key){return std::pair<uint32_t,uint32_t>{a.tree,a.branch}<key;});auto& parent=z.stemCache.at(size_t(br-s.branch.begin())).b;auto& st=z.stemCache.at(size_t(br-s.branch.begin())+1+C::twig_group(parent,uint16_t(s.id[sample])));
 z.wood(st.b,g.canonical[ti],vv(s.trees[ti].anchor),st.ordinal,st.arc);z.flush();z.leavesAll(s,sample);assert(z.k.compoundLeaves==1&&z.k.compoundLeaflets>=5&&z.k.compoundStem>0&&z.k.compoundLamina>0&&z.k.compoundAttach==0);z.report("compound-specimen",on,0);z.save(on?"compound-specimen-on.ppm":"compound-specimen-off.ppm");assert(s.checksum()==csum&&canonical_checksum(g)==tsum);return z.hash();};
 auto sc0=specimen(false),sc1=specimen(true);assert(sc0!=sc1);
 if(argc>4&&std::string(argv[4])=="--benchmark"){
   auto start=std::chrono::steady_clock::now();uint64_t inside=0,samples=0,totalTri=0;std::set<uint64_t> hashes;
   for(unsigned i=0;i<30;i++){float theta=(float(i)-14.5f)*.0075f;V eye=wideEye+V{24.f*theta,0,-7.f*theta};auto q=run("wind-camera",eye,wideLook,fit*.97f,20+i,true,false);hashes.insert(q);inside+=z.k.inside;samples+=z.k.tex;totalTri+=z.k.submitted;}
   double sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-start).count();assert(hashes.size()==30);
   std::cout<<"actualMotionFrames=30 distinct="<<hashes.size()<<" visibleEvaluations="<<inside<<" nativeTexmatSamples="<<samples<<" submittedTriangles="<<totalTri<<" seconds="<<sec<<" fps="<<30/sec<<"\n";
 }
 // Canonical loss diff replay, no render-side mutation.
 std::vector<Patch> delta;std::vector<T::Event> journal;constexpr uint32_t time=200*24;
 for(size_t i=42;i<n;i+=997){auto id=s.id[i];auto ev=T::author(g.canonical[uint32_t(id>>32)-1],time,T::Op::LeafLoss,uint16_t(id>>16),uint16_t(id),0);assert(T::apply(g.canonical[ev.tree_id-1],ev));journal.push_back(ev);delta.push_back({id,s.size[i],s.season[i],0,time});}
 s.apply(delta,time);z.buildGroups(s);auto after=s.checksum(),atree=canonical_checksum(g);auto second=build(n,ageYears);assert(second.leaf.checksum()==csum&&canonical_checksum(second)==tsum);for(auto&e:journal)assert(T::apply(second.canonical[e.tree_id-1],e));second.leaf.apply(delta,time);assert(second.leaf.checksum()==after&&canonical_checksum(second)==atree);
 // The same native renderer consumes the new sparse canonical state: actual changed pixels and preserved identities.
 csum=after;tsum=atree;auto lossH=run("post-loss",wideEye,wideLook,fit,0,true,false);assert(z.k.active==n-delta.size()&&lossH!=h1);auto lossOpticalHash=z.fieldHash;
 const auto originalPaths=s.branch.size();auto pr=T::author(g.canonical.at(0),time,T::Op::Prune,2,0,0);assert(T::apply(g.canonical.at(0),pr));assert(T::apply(second.canonical.at(0),pr));
 auto changed=refreshDerivedTree(g,0),otherChanged=refreshDerivedTree(second,0);assert(changed>0&&changed==otherChanged&&s.branch.size()<originalPaths&&s.branch.size()==second.leaf.branch.size());
 csum=s.checksum();tsum=canonical_checksum(g);assert(csum==second.leaf.checksum()&&tsum==canonical_checksum(second));z.buildWood(g);
 auto pruneH=run("post-prune",wideEye,wideLook,fit,0,true,true);assert(z.k.active==n-delta.size()-changed&&pruneH!=lossH);size_t prunePaths=s.branch.size();
 auto restore=T::author(g.canonical.at(0),time,T::Op::Restore,2,0,0);assert(T::apply(g.canonical.at(0),restore));assert(T::apply(second.canonical.at(0),restore));auto restored=refreshDerivedTree(g,0);assert(restored==changed&&refreshDerivedTree(second,0)==changed&&s.branch.size()==originalPaths);
 csum=s.checksum();tsum=canonical_checksum(g);assert(csum==after&&csum==second.leaf.checksum()&&tsum==canonical_checksum(second));z.buildWood(g);
 auto restoreH=run("post-restore",wideEye,wideLook,fit,0,true,false);assert(restoreH==lossH&&z.k.active==n-delta.size());assert(z.fieldHash==lossOpticalHash);
 std::cout<<"pruneRestoreActualNative=1 pruneChangedLeaves="<<changed<<" prunedPaths="<<originalPaths-prunePaths<<" stableResident="<<s.n()<<" eventBytes="<<2*T::EVENT_SIZE<<" restoredPixelHash="<<restoreH<<" originalPostLossHash="<<lossH<<"\n";
 std::cout<<"lossEvents="<<delta.size()<<" deltaBytes="<<delta.size()*16<<" journalBytes="<<journal.size()*T::EVENT_SIZE<<" replayExact=1 afterActive="<<(n-delta.size())<<"\n";
 // Actual growing native carrier: explicit three-hour canonical journal and rebind, not render-only interpolation.
 if(growthTest){
  const unsigned ti=0;auto base=g.canonical[ti];T::Bytes j;auto&t=g.canonical[ti];
  auto lo=std::lower_bound(s.id.begin(),s.id.end(),uint64_t(t.tree_id)<<32)-s.id.begin();
  auto hi=std::lower_bound(s.id.begin(),s.id.end(),uint64_t(t.tree_id+1)<<32)-s.id.begin();
  std::vector<T::Vec3> old;old.reserve(hi-lo);for(size_t i=lo;i<hi;i++)old.push_back({s.x[i],s.y[i],s.z[i]});
  auto frozenIDs=s.id;auto oldCanonical=T::snapshot(t);
  auto at=time;T::append(t,j,T::author(t,++at,T::Op::Advance));T::append(t,j,T::author(t,++at,T::Op::Health,0,0,58000));T::append(t,j,T::author(t,++at,T::Op::Water,0,0,61100));
  second.canonical[ti]=T::replay(base,j);assert(T::snapshot(t)==T::snapshot(second.canonical[ti])&&T::snapshot(t)!=oldCanonical);
  auto a=refreshDerivedTree(g,ti),bb=refreshDerivedTree(second,ti);assert(a==bb&&s.id==frozenIDs&&s.id==second.leaf.id&&s.checksum()==second.leaf.checksum()&&canonical_checksum(g)==canonical_checksum(second));
  uint64_t maximum=0,moved=0;for(size_t i=lo;i<hi;i++){auto d=T::minus(old[i-lo],{s.x[i],s.y[i],s.z[i]});uint64_t q=C::dot(d,d);moved+=q>0;maximum=std::max(maximum,q);}assert(moved>0&&maximum<1000000);
  csum=s.checksum();tsum=canonical_checksum(g);z.buildWood(g);auto gh=run("growth-native",wideEye,wideLook,fit,0,true,true);auto gh2=run("growth-native-repeat",wideEye,wideLook,fit,0,true,false);assert(gh==gh2);
  std::cout<<"growthNativeReplayExact=1 ageYears="<<ageYears<<" resident="<<s.n()<<" reboundLeaves="<<hi-lo<<" movedLeaves="<<moved<<" maxStepMM="<<sqrt(double(maximum))/1000<<" journalBytes="<<j.size()<<" pixelHash="<<gh<<" changedFromPreGrowth="<<(gh!=restoreH)<<"\n";
 }
 struct rusage ru{};getrusage(RUSAGE_SELF,&ru);std::cout<<"peakRSSKiB="<<ru.ru_maxrss<<" limitDecimalBytes=256000000\n";if(uint64_t(ru.ru_maxrss)*1024>=256000000)return 3;
 }catch(const std::exception&e){std::cerr<<e.what()<<"\n";return 1;}}

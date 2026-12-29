#include <numeric>
#include "render-piccadilly.hpp"
#include "adapters/crowd.hpp"
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "fleetdraw.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <chrono>
#include "multifleet.hpp"
#include "fleet-data.hpp"
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int,int){}
struct State{std::vector<U> rgb;std::vector<float> dep;std::vector<uint8_t> lens;uint64_t h=0,lensFaces=0,em=0,writes=0;};
static bool same(const State&a,const State&b){return a.rgb==b.rgb&&a.dep==b.dep&&a.h==b.h;}
void raw(const State&s){assert(fwrite(s.rgb.data(),sizeof(U),s.rgb.size(),stdout)==s.rgb.size());assert(fwrite(s.dep.data(),sizeof(float),s.dep.size(),stdout)==s.dep.size());}
template<class T> static uint64_t geo(const T& ts){
 uint64_t h=14695981039346656037ull;
 for(auto&t:ts)for(auto*p:{&t.a,&t.b,&t.c})for(auto q:{p->p.x,p->p.y,p->p.z,p->u,p->v}){
  uint32_t u;std::memcpy(&u,&q,4);h=(h^u)*1099511628211ull;
 }return h;
}
int main(int argc,char**argv){
 const bool baseline=argc>1&&!strcmp(argv[1],"baseline"),write=argc>1&&!strcmp(argv[1],"pair");
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 f->resolution(1);assert(f->width==1280&&f->height==720&&f->texmatBank.enabled());
 f->brixtonTransport=false;f->cycleAmbient={.70f,.81f,.95f};f->cycleSunDir=V{.65f,.75f,-.10f}.normal();f->cycleSunTint={1.45f,1.28f,1.12f};f->cycleNight=0;f->focus=f->width*.87f;f->wet=.22f;f->c3Glass=true;
 FleetMesh car;std::array<FleetMesh::Pivot,4> pv={};assert(FleetMesh::load(car,"CitroenC3",{3.987685f,1.617110f,1.850848f},pv,false));assert(car.faces.size()==22827&&!car.paint.empty());
 auto source=car.faces;
#ifdef SOL_C3_PROBE
 assert(car.c3HeadLensTrusted&&c3_head_lens::validate(car.faces,c3_head_lens::sourceCRC));
 assert(!c3_head_lens::validate(car.faces,c3_head_lens::sourceCRC^1u));
 auto a0=car.faces[18638];car.faces[18638].pad[1]=13;assert(!c3_head_lens::validate(car.faces,c3_head_lens::sourceCRC));car.faces[18638]=a0;
 auto a1=car.faces[22543];car.faces[22543].lamp=0;assert(!c3_head_lens::validate(car.faces,c3_head_lens::sourceCRC));car.faces[22543]=a1;
 for(int j=1;j<=1024;j++)for(float k:{1.f,2.f,4.f}){auto p=c3_head_lens::stack(j/1024.f,k);assert(p.reflection>=0&&p.transmission>=0&&p.absorption>=0&&std::abs(p.reflection+p.transmission+p.absorption-1.f)<1e-6f);}
#endif
 const V eyes[]={{5.58f,1.43f,0.0f},{5.5f,1.78f,2.15f},{5.5f,1.78f,-2.15f},{-5.6f,1.75f,1.4f}};
 size_t sum=0;
 for(unsigned v=0;v<4;v++){
  f->eye=eyes[v];V look{0,.80f,0};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
  auto render=[&](bool active,bool head,bool omit,bool illum){
   f->useLuminar=illum;f->brixtonMode=illum;f->usePaintLayers=true;
   f->c3PaneTouched.assign(f->image.size(),0);f->c3Laminated.fill(0);f->c3Tempered.fill(0);
   f->tris.clear();for(auto&b:f->bins)b.clear();std::fill(f->depth.begin(),f->depth.end(),0.f);f->texmatShaded.fill(0);f->carMaterialPixels.fill(0);std::fill(f->image.begin(),f->image.end(),pack(V{70,81,98}));
   f->paintVisible.assign(f->image.size(),0);f->vehiclePaintWrites.fill(0);f->vehicleMatteWrites.fill(0);
#ifdef SOL_C3_PROBE
   car.c3HeadLens=active;f->c3SkipHeadLens=omit;f->c3HeadLensTouched.assign(f->image.size(),0);f->c3HeadLensWrites.fill(0);
#else
   (void)active;(void)omit;
#endif
   teef_lamps::Input ctl{};ctl.dipped=head;teef_lamps::State st{};car.draw(*f,{0,0,0},0,0,ctl,st,0);
   State p; p.h=geo(f->tris);
   for(auto&t:f->tris){
    p.em+=t.tex==Frame::CAR_LAMP;
#ifdef SOL_C3_PROBE
    p.lensFaces+=t.tex==Frame::C3_HEAD_LENS;
#endif
   }
   f->raster();p.rgb=f->image;p.dep=f->depth;
#ifdef SOL_C3_PROBE
   p.writes=std::accumulate(f->c3HeadLensWrites.begin(),f->c3HeadLensWrites.end(),0ull);p.lens=f->c3HeadLensTouched;
#endif
   return p;
  };
  auto off=render(false,true,false,true),offNoLum=render(false,true,false,false);
  if(baseline){raw(off);raw(offNoLum);continue;}
#ifdef SOL_C3_PROBE
  auto on=render(true,true,false,true),re=render(true,true,false,true),no=render(true,true,true,true),dark=render(true,false,false,true);
  auto onNoLum=render(true,true,false,false);
  assert(same(offNoLum,onNoLum)&&onNoLum.writes==0);
  assert(off.h==on.h&&on.h==dark.h&&same(on,re)&&on.lens==re.lens&&on.dep==no.dep&&dark.dep==on.dep);
  assert(off.em==on.em&&on.em==no.em&&on.em>0);
  size_t changed=0,changedOld=0,outside=0,depthOutside=0,seen=0,sourceLight=0;
  for(size_t i=0;i<on.rgb.size();i++){
   const bool m=on.lens[i];seen+=m;changed+=on.rgb[i]!=no.rgb[i];
   changedOld+=on.rgb[i]!=off.rgb[i];
   outside+=(!m&&(on.rgb[i]!=no.rgb[i]||on.rgb[i]!=off.rgb[i]));depthOutside+=(!m&&on.dep[i]!=off.dep[i]);
   sourceLight+=m&&on.rgb[i]!=dark.rgb[i];
  }
  assert(outside==0&&depthOutside==0);
  if(v<3)assert(changed&&sourceLight&&seen);else assert(changed==0&&changedOld==0&&seen==0);
  sum+=changed;
  fprintf(stderr,"view=%u clip_aperture_tris=%zu visible_lens=%zu optics_writes=%zu changed_vs_stock=%zu changed_vs_no_lens=%zu nonowned=%zu depth_nonowned=%zu head_toggle_lens=%zu native_emitter_draws=%zu geometryUV_same=1 no_lens_depth_same=1 replay=1\n",v,on.lensFaces,seen,on.writes,changedOld,changed,outside,depthOutside,sourceLight,on.em);
  if(write){raw(off);raw(on);raw(dark);}
#endif
 }
 assert(memcmp(source.data(),car.faces.data(),source.size()*sizeof(FleetMesh::Tri))==0);
#ifdef SOL_C3_PROBE
 if(!baseline)assert(sum>0);
#endif
}

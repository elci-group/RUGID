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
#include <iomanip>
#include "multifleet.hpp"
#include "fleet-data.hpp"
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int,int){}
static uint64_t hash(const void*d,size_t n){uint64_t h=1469598103934665603ULL;auto p=(const unsigned char*)d;for(size_t i=0;i<n;i++)h=(h^p[i])*1099511628211ULL;return h;}
struct Out{std::vector<U>rgb;std::vector<float>depth;std::vector<Tri>tris;std::vector<uint8_t>mask;uint64_t writes;};
static bool eq(V a,V b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
static bool eq(Point a,Point b){return eq(a.p,b.p)&&eq(a.l,b.l)&&a.u==b.u&&a.v==b.v;}
void compare(const Out&a,const Out&b,bool active){
 assert(a.depth==b.depth&&a.tris.size()==b.tris.size());
 unsigned tagged=0;
 for(size_t i=0;i<a.tris.size();i++){auto x=a.tris[i],y=b.tris[i];assert(eq(x.a,y.a)&&eq(x.b,y.b)&&eq(x.c,y.c)&&x.tex==y.tex&&x.lod==y.lod&&eq(x.normal,y.normal)&&eq(x.material.incident,y.material.incident)&&eq(x.material.halfway,y.material.halfway)&&x.material.direct==y.material.direct&&eq(x.dltAlbedo,y.dltAlbedo));
#ifdef CANDIDATE
 if(y.dltPatch==Frame::SP_TYRE_TAG){assert(active&&x.dltPatch==-1);++tagged;}else
#endif
 assert(x.dltPatch==y.dltPatch);}
 unsigned changed=0,outside=0,visible=0;
 for(size_t i=0;i<a.rgb.size();i++){bool d=a.rgb[i]!=b.rgb[i];changed+=d;visible+=b.mask[i]!=0;outside+=d&&!b.mask[i];}
 std::cout<<" tris="<<a.tris.size()<<" tagged="<<tagged<<" touched="<<visible<<" writes="<<b.writes<<" changed="<<changed<<" outside="<<outside<<" depth_exact=1 geom_uv_light_exact=1";
 assert(!outside);if(active){assert(tagged&&visible&&changed&&b.writes);}else assert(!tagged&&!visible&&!changed&&!b.writes);
}
static void ppm(const Out&o,const std::string&path,int w,int h){std::ofstream s(path,std::ios::binary);s<<"P6\n"<<w<<" "<<h<<"\n255\n";for(auto x:o.rgb){unsigned char rgb[3]={uint8_t(x),uint8_t(x>>8),uint8_t(x>>16)};s.write((char*)rgb,3);}}
int main(int argc,char**argv){
 assert(argc==4);const bool expect=std::string(argv[2])=="yes";
 auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);
 bool bank=f->texmatBank.enabled();f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->cycleAmbient={.70f,.81f,.95f};f->cycleSunDir=V{-.45f,.78f,-.44f}.normal();f->cycleSunTint={1.9f,1.62f,1.32f};f->cycleNight=0;
 FleetMesh car;std::array<FleetMesh::Pivot,4> pv{};for(auto&p:pv)p.rad=0;assert(FleetMesh::load(car,"Sprinter",{5.92940831f,2.56063573f,2.32758369f},pv,false));assert(car.spSourceVerified);
 teef_lamps::Input ctl{};teef_lamps::State st{};f->spGlass=true;f->spCovers=true;f->usePaintLayers=true;f->spSourceAxes=true;
 for(int pose=0;pose<3;pose++){
 auto capture=[&](int on,bool lum){
#ifdef CANDIDATE
  assert(f->enableSpTyre(on,argv[1])==(bool(on)&&expect));
  f->spTyreMask.assign(f->image.size(),0);f->spTyreSamples.fill(0);
#endif
  f->useLuminar=lum;f->brixtonMode=lum;f->focus=f->width*(pose==2?1.0f:.82f);f->eye=pose==0?V{6.8f,1.6f,5.8f}:pose==1?V{-6.8f,1.6f,-5.8f}:V{2.54f,.43f,2.1f};V look=pose==2?V{1.932f,.36f,.94f}:V{0,1.2f,0};
  f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->wet=0;
  f->regionalLights={{f->eye+V{.8f,2.f,.6f},8.f}};f->tris.clear();for(auto&b:f->bins)b.clear();std::fill(f->depth.begin(),f->depth.end(),0.f);f->texmatShaded.fill(0);f->carMaterialPixels.fill(0);std::fill(f->image.begin(),f->image.end(),pack(V{98,115,135}));
  car.draw(*f,{0,0,0},0,0,ctl,st,120);f->raster();
#ifdef CANDIDATE
  return Out{f->image,f->depth,f->tris,f->spTyreMask,std::accumulate(f->spTyreSamples.begin(),f->spTyreSamples.end(),0ull)};
#else
  return Out{f->image,f->depth,f->tris,std::vector<uint8_t>(f->image.size()),0};
#endif
 };
 auto a=capture(false,true);if(std::string(argv[3])=="raw"){fwrite(a.rgb.data(),4,a.rgb.size(),stdout);fwrite(a.depth.data(),4,a.depth.size(),stdout);continue;}std::cout<<"pose="<<pose<<" OFF rgb="<<hash(a.rgb.data(),a.rgb.size()*4)<<" depth="<<hash(a.depth.data(),a.depth.size()*4);
#ifdef CANDIDATE
 auto b=capture(true,true),c=capture(true,true),z=capture(false,true);
 compare(a,b,expect&&bank);assert(b.rgb==c.rgb&&b.depth==c.depth&&b.mask==c.mask&&b.writes==c.writes&&a.rgb==z.rgb&&a.depth==z.depth);
 auto d=capture(false,false),e=capture(true,false);compare(d,e,false);std::cout<<" repeat_exact=1 optout_exact=1 dark_exact=1 on_rgb="<<hash(b.rgb.data(),b.rgb.size()*4);
 if(expect&&bank){auto n=capture(2,true),m=capture(3,true);assert(n.depth==b.depth&&m.depth==b.depth&&n.mask==b.mask&&m.mask==b.mask);unsigned dn=0,dm=0;for(size_t i=0;i<b.rgb.size();++i){if(n.rgb[i]!=b.rgb[i]){assert(b.mask[i]);++dn;}if(m.rgb[i]!=b.rgb[i]){assert(b.mask[i]);++dm;}}assert(dn&&dm);std::cout<<" ORM_ablation="<<dn<<" normal_ablation="<<dm;}
 if(std::string(argv[3])=="images"){ppm(a,"off-"+std::to_string(pose)+".ppm",f->width,f->height);ppm(b,"on-"+std::to_string(pose)+".ppm",f->width,f->height);}
#endif
 std::cout<<"\n";
 }
}

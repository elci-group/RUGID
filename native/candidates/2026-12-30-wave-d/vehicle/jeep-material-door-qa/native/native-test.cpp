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
void Frame::lensBand(int lo,int hi){}
void ppm(Frame&f,const std::string&file){std::ofstream o(file,std::ios::binary);o<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto x:f.image){unsigned char rgb[3]={uint8_t(x),uint8_t(x>>8),uint8_t(x>>16)};o.write((char*)rgb,3);}}
uint64_t hash(const void*data,size_t n){uint64_t h=1469598103934665603ULL;auto p=(const unsigned char*)data;for(size_t i=0;i<n;i++)h=(h^p[i])*1099511628211ULL;return h;}
int main(){
 FleetDraw mini;auto park=std::make_unique<Park>();auto f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});f->resolution(1);assert(f->texmatBank.enabled());f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->cycleAmbient={.70f,.81f,.95f};f->cycleSunDir=V{-.45f,.78f,-.44f}.normal();f->cycleSunTint={1.9f,1.62f,1.32f};f->cycleNight=0;f->focus=f->width*.93f;
 teef_lamps::Input ctl{};teef_lamps::State st{};
 auto render=[&](const FleetMesh* p,const char*name,int mode,int pose,float wet){
  V e=p?p->extent:V{1.9f,.75f,.95f};float d=std::max(e.x*1.72f,.95f);
  f->eye=V{(pose?-.7f:1.0f)*d,.58f*d,(pose?1.0f:.86f)*d};V look{0,e.y,0};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
  f->wet=wet;f->tris.clear();for(auto&b:f->bins)b.clear();std::fill(f->depth.begin(),f->depth.end(),0.f);f->texmatShaded.fill(0);f->carMaterialPixels.fill(0);std::fill(f->image.begin(),f->image.end(),pack(V{98,115,135}));
#ifndef LEGACY_TEST
  f->usePaintLayers=mode!=0;f->forceMattePaint=mode==2;f->vehiclePaintDirt=mode==3?.65f:0.f;f->paintVisible.assign(f->image.size(),0);f->vehiclePaintWrites.fill(0);f->vehicleMatteWrites.fill(0);
#endif
  if(p)p->draw(*f,{0,0,0},.15f,1.75f,ctl,st,120);else mini.draw(*f,{0,0,0},.15f,ctl,st,120);
  f->raster();uint64_t gh=0;for(auto&t:f->tris){gh^=hash(&t.a.p,sizeof(t.a.p))+hash(&t.b.p,sizeof(t.b.p))*3+hash(&t.c.p,sizeof(t.c.p))*5;}
  if(mode==0&&pose==0)std::cout<<"BASE "<<name<<" tris "<<f->tris.size()<<" geo "<<gh<<" image "<<hash(f->image.data(),f->image.size()*4)<<" depth "<<hash(f->depth.data(),f->depth.size()*4)<<"\n";
  return std::make_tuple(f->image,f->depth,gh);
 };
 FleetMesh car;std::array<FleetMesh::Pivot,4> pv={};pv[0]={{1.2912f,.409387f,.794474f},.4162f,1};pv[1]={{-1.01666f,.409387f,.794474f},.4162f,1};pv[2]={{1.2912f,.409387f,-.790586f},.4162f,1};pv[3]={{-1.01666f,.409387f,-.790586f},.4162f,1};assert(FleetMesh::load(car,"JeepWrangler",{3.86622047f,1.87793595f,1.90519643f},pv,false));assert(!car.paint.empty());auto a=render(&car,"JeepWrangler",0,0,0);auto b=render(&car,"JeepWrangler",1,0,0); assert(std::get<1>(a)==std::get<1>(b)&&std::get<2>(a)==std::get<2>(b));int changed=0,nonpaint=0;for(size_t i=0;i<f->image.size();i++){bool x=std::get<0>(a)[i]!=std::get<0>(b)[i];changed+=x;nonpaint+=x&&!f->paintVisible[i];}assert(changed>0&&nonpaint==0);ppm(*f,"native-stock.ppm");auto repeat=render(&car,"JeepWrangler",1,0,0);assert(repeat==b);auto matte=render(&car,"JeepWrangler",2,0,0);assert(std::get<1>(matte)==std::get<1>(b)&&std::get<0>(matte)!=std::get<0>(b));f->focus*=.70f;render(&car,"JeepWrangler-review",1,0,0);ppm(*f,"native-review.ppm");std::cout<<"PASS native host triangles "<<car.faces.size()<<" A/B changed pixels "<<changed<<" nonpaint changed "<<nonpaint<<" same depth and geometry; repeat exact; stock and forced matte differ\n"; }

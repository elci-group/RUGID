#include <numeric>
#include <cassert>
#include <fstream>
#include <iostream>
#include <tuple>
#include "render-piccadilly.hpp"
#include "adapters/crowd.hpp"
#define TEEF_PICCADILLY_HUMAN_RENDER "human-render.hpp"
#include "adapters/draw.hpp"
#include "fleetdraw.hpp"
#include "multifleet.hpp"
#include "fleet-data.hpp"
void Frame::lensBand(int lo,int hi){}
void ppm(Frame&f,const char*path){std::ofstream o(path,std::ios::binary);o<<"P6\n"<<f.width<<" "<<f.height<<"\n255\n";for(auto x:f.image){unsigned char b[]={uint8_t(x),uint8_t(x>>8),uint8_t(x>>16)};o.write((char*)b,3);}}
struct Opt {uint8_t type,side;uint16_t reserved;float p[3][5];};static_assert(sizeof(Opt)==64);
bool get(const char*path,std::vector<Opt>&out){std::vector<unsigned char> b,raw;if(!FleetDraw::raw(path,b)||b.size()<20||memcmp(b.data(),"JEEPOPT1",8))return false;unsigned n=FleetDraw::u(b.data()+8),len=FleetDraw::u(b.data()+12),crc=FleetDraw::u(b.data()+16);if(n!=10432||len!=n*64||crc!=2069600495u||!FleetDraw::inflateBlob(b,20,len,crc,raw))return false;std::vector<Opt> c(n);memcpy(c.data(),raw.data(),len);for(auto&t:c){if(t.type>4||t.side>1||t.reserved)return false;for(auto&v:t.p)for(auto x:v)if(!std::isfinite(x))return false;}out.swap(c);return true;}
int main(int argc,char**argv){if(argc==2){std::vector<Opt> f;return get(argv[1],f)?0:3;}
 auto p=std::make_unique<Park>();auto f=std::make_unique<Frame>(*p,Frame::DistrictProbeTag{});f->resolution(1);assert(f->texmatBank.enabled());f->useLuminar=true;f->brixtonMode=true;f->brixtonTransport=false;f->cycleAmbient={.78f,.82f,.93f};f->cycleSunDir=V{.56f,.66f,.46f}.normal();f->cycleSunTint={1.68f,1.50f,1.30f};f->cycleNight=0;f->focus=f->width*.98f;f->jpInspectOptics=true;
 FleetMesh car;std::array<FleetMesh::Pivot,4> pv{};assert(FleetMesh::load(car,"JeepWrangler",{3.86622f,1.87794f,1.90520f},pv,false)&&car.jpSourceVerified);
 std::vector<Opt> surf;assert(get("JeepWrangler.optz",surf));teef_lamps::Input ctl{};teef_lamps::State st{};
 for(int pose:{0,1}){
 f->eye=pose?V{2.24f,1.15f,.633f}:V{4.8f,1.72f,3.40f};V look=pose?V{1.62f,.968f,.4066f}:V{0,.88f,0};f->forward=(look-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();
 auto render=[&](int mode){f->tris.clear();for(auto&b:f->bins)b.clear();std::fill(f->depth.begin(),f->depth.end(),0.f);std::fill(f->image.begin(),f->image.end(),pack(V{99,114,130}));f->jpLampMask.assign(f->image.size(),0);f->jpCoverMask.assign(f->image.size(),0);car.draw(*f,{0,0,0},0,0,ctl,st,120);
 if(mode)for(auto&t:surf){if(mode==1&&t.type==4)continue;auto v=[&](int i){return Point{f->camera({t.p[i][0],t.p[i][1],t.p[i][2]}),t.p[i][3],t.p[i][4],{150,145,138}};};f->tri(v(0),v(1),v(2),160+t.type,.03f);}
 f->raster();return std::make_tuple(f->image,f->depth);};
 auto a=render(0);if(pose)ppm(*f,"optic-before.ppm");auto b=render(1),c=render(2);if(pose)ppm(*f,"optic-after.ppm");
 int full=0,depth=0,out=0,cover=0,outC=0;
 for(size_t i=0;i<f->image.size();i++){bool change=std::get<0>(a)[i]!=std::get<0>(c)[i];full+=change;bool dep=std::get<1>(a)[i]!=std::get<1>(c)[i];depth+=dep;out+=(change||dep)&&!f->jpLampMask[i];bool co=std::get<0>(b)[i]!=std::get<0>(c)[i];cover+=co;outC+=co&&!f->jpCoverMask[i];}
 assert(full>20&&depth>0&&out==0&&cover>5&&outC==0&&std::get<1>(b)==std::get<1>(c));assert(render(2)==c);
 std::cout<<"PASS pose "<<pose<<" fullDelta="<<full<<" hardwareDepthDelta="<<depth<<" outsideVisibleInsert="<<out<<" coverOnlyRGB="<<cover<<" outsideVisibleCover="<<outC<<"; covers leave opaque depth exact; replay exact."<<std::endl;
 }
}

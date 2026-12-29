#include <render.hpp>
#include "rugid/submacro.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <memory>
#include <cstring>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using namespace rugid_submacro;
struct Result{std::vector<uint32_t> rgb;std::vector<float> depth;std::vector<float> geometry;uint64_t reads=0;std::size_t tris=0;};
static void ppm(const char* path,const Result&r,int W,int H){std::ofstream f(path,std::ios::binary);f<<"P6\n"<<W<<" "<<H<<"\n255\n";for(auto p:r.rgb){unsigned char c[]={uint8_t(p),uint8_t(p>>8),uint8_t(p>>16)};f.write((char*)c,3);}}
int main(){
 auto park=std::make_unique<Park>();auto frame=std::make_unique<Frame>(*park);auto&f=*frame;f.resolution(1);
 f.useLuminar=true;f.useLuminarMoving=false;f.useCharacterShadows=false;f.useLuminarTransport=false;f.wallTexmatEnabled=true;f.brixtonMode=false;f.fogRamp=0;f.wet=0;
 assert(f.texmatBank.enabled()&&f.texmatBank.tile(9));f.focus=800;
 const V O{40,3,40};f.eye=O+V{0,0,2.5f};f.forward={0,0,-1};f.right={1,0,0};f.up={0,1,0};f.regionalLights={{O+V{.2f,1.f,1.8f},5.f}};
 // Two identical actual wall texture pages, left explicitly owned, right unbound.
 const int page=9;const uint64_t owner=4242;
 World w;Profile P;P.waterQ=0;P.heatQ=0;assert(w.addTile({0,0,0},P));auto dry=Chart::capture(w,{0,0,0},owner,page);
 auto render=[&](Chart c,bool enabled,bool tagged,uint64_t requested){
   f.useSubmacro=enabled;f.submacroCharts[0]=c;f.submacroReads.fill(0);f.texmatShaded.fill(0);f.wallTexmatShaded.fill(0);
   f.tris.clear();for(auto&b:f.bins)b.clear();f.glow.clear();f.image.assign(f.width*f.height,pack(V{38,42,50}));f.depth.assign(f.image.size(),0);
   auto quad=[&](float x,bool own){V a=O+V{x,-.7f,0},b=O+V{x+1.2f,-.7f,0},c=O+V{x+1.2f,.7f,0},d=O+V{x,.7f,0};if(own&&tagged)f.submacroFace(a,b,c,d,{.82f,.82f,.82f},page,0,requested);else f.wallFace(a,b,c,d,{.82f,.82f,.82f},page);};
   quad(-1.35f,true);quad(.15f,false);
   std::vector<float> geo;for(auto&t:f.tris){for(auto point:{t.a,t.b,t.c})for(float v:{point.p.x,point.p.y,point.p.z,point.u,point.v,point.l.x,point.l.y,point.l.z})geo.push_back(v);geo.push_back(t.lod);}
   f.raster();return Result{f.image,f.depth,geo,f.submacroPixels(),f.tris.size()};
 };
 auto original=render(dry,false,false,owner),off=render(dry,false,true,owner),onDry=render(dry,true,true,owner);
 assert(original.rgb==off.rgb&&off.rgb==onDry.rgb&&original.depth==onDry.depth&&original.geometry==onDry.geometry);
 auto apply=[&](Event e){assert(w.submit(e)==Admission::Queued);};
 // Nonuniform diagonal deposit to show local changes instead of global texture tint.
 for(int z=0;z<8;++z)for(int x=0;x<8;++x)if(x<z+2)apply({1,rugid_submacro::U(1+z*8+x),{x,7,z},Kind::WaterIn,150000+I(4000*x),20000});
 w.step(4);auto wet=Chart::capture(w,{0,0,0},owner,page);auto onWet=render(wet,true,true,owner),wrong=render(wet,true,true,owner+1),disabled=render(wet,false,true,owner);
 assert(wrong.rgb==original.rgb&&disabled.rgb==original.rgb&&onWet.depth==original.depth&&onWet.geometry==original.geometry&&onWet.reads>0);
 for(int z=0;z<8;++z)for(int x=0;x<8;++x)if(x<z+2){auto s=w.state({x,7,z});apply({2,rugid_submacro::U(100+z*8+x),{x,7,z},Kind::Energy,-s.E-500000,0});}
 w.step(4);auto ice=Chart::capture(w,{0,0,0},owner,page);auto onIce=render(ice,true,true,owner);assert(onIce.depth==original.depth&&onIce.geometry==original.geometry);
 auto repeat=render(ice,true,true,owner);assert(repeat.rgb==onIce.rgb&&repeat.depth==onIce.depth);
 uint64_t wetPixels=0,icePixels=0,different=0,unbound=0,background=0;
 for(int y=0;y<f.height;++y)for(int x=0;x<f.width;++x){std::size_t i=y*f.width+x;bool a=original.rgb[i]!=onWet.rgb[i],b=original.rgb[i]!=onIce.rgb[i];wetPixels+=a;icePixels+=b;different+=onWet.rgb[i]!=onIce.rgb[i];if(x>=f.width/2&&(a||b))++unbound;if(original.depth[i]==0&&(a||b))++background;}
 std::cerr<<"pixels "<<wetPixels<<" "<<icePixels<<" "<<different<<" "<<unbound<<" "<<background<<"\n";assert(wetPixels&&icePixels&&different&&unbound==0&&background==0);
 ppm("proof/native-dry.ppm",original,f.width,f.height);ppm("proof/native-wet.ppm",onWet,f.width,f.height);ppm("proof/native-freeze.ppm",onIce,f.width,f.height);
 std::cout<<"PASS native="<<f.width<<"x"<<f.height<<" wet_changed="<<wetPixels<<" frozen_changed="<<icePixels<<" wet_vs_ice="<<different<<" unbound_changed="<<unbound<<" background_changed="<<background<<" chart_reads="<<onWet.reads<<" depth_exact=1 geometry_exact=1 disabled_exact=1 dry_exact=1 wrong_owner_exact=1 repeat_exact=1 triangles="<<onWet.tris<<" sizeof_Tri="<<sizeof(Tri)<<"\n";
}

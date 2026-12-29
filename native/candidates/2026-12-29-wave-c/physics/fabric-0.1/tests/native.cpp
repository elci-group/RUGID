#include <render.hpp>
#include "fabric-frame.hpp"
#include "fabric-nedo.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <iomanip>
#include <memory>
#include <cstring>
double now(){return 0;}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using namespace rugid_fabric;
struct Result{std::vector<U> image;std::vector<float> depth;uint64_t reads;size_t tris;};
static void ppm(const char* name,const Result&r,int w,int h){std::ofstream f(name,std::ios::binary);f<<"P6\n"<<w<<" "<<h<<"\n255\n";for(auto p:r.image){unsigned char rgb[]={uint8_t(p),uint8_t(p>>8),uint8_t(p>>16)};f.write((char*)rgb,3);}}
int main(int argc,char**){
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park);auto& f=*fr;
 f.resolution(1);f.useLuminar=true;f.useLuminarMoving=false;f.useCharacterShadows=false;f.useLuminarTransport=false;f.brixtonMode=false;f.fogRamp=0;f.wet=0;
 bool bank=f.texmatBank.enabled()&&f.texmatBank.tile(68);assert(bank==(argc==1));f.focus=800;
 uint64_t totalChanged=0,totalReads=0,totalPixels=0;
 for(int i=0;i<(bank?5:1);++i){
  World w;unsigned side=i==4?13:25;w.addPanel(side,side,1.2,1.2,{-.6,0,-.6},preset(Weave(i%4)),true);w.ball={{0,.38,0},{0,-.4,0},.20,.15,true};
  auto proposal=i==4?rugid_fabric_nedo::bind(w):Proposal{};unsigned neuralAccept=0;for(int t=0;t<112;++t){auto st=w.step(1./240.,{0,-9.81,0},{},{},i==4?24:48,proposal);neuralAccept+=st.backendAccepted;}if(i==4)assert(neuralAccept>0);
  V O{40,2,40};f.eye=O+V{1.25f,1.5f,1.60f};V target=O+V{0,-.07f,0};f.forward=(target-f.eye).normal();f.right=f.forward.side().normal();f.up=cross(f.right,f.forward).normal();
  f.regionalLights={{O+V{.15f,1.8f,.65f},5.f},{O+V{-.8f,.7f,-.7f},3.f}};
  auto render=[&](bool mat,bool dedicated,bool luminar,bool macro){
    f.useLuminar=luminar;f.useFabricMaterial=mat;f.fabricSamples.fill(0);f.texmatShaded.fill(0);f.tris.clear();for(auto&x:f.bins)x.clear();f.glow.clear();f.image.assign(f.width*f.height,pack(V{41,47,56}));f.depth.assign(f.image.size(),0);
    size_t count=rugid_fabric_frame::submit(f,w,O,dedicated);assert(count==w.faces.size());
    f.ball(O+rugid_fabric_frame::toV(w.ball.p),float(w.ball.radius),{210,150,75});
    if(!macro){ // independent non-fabric witness in foreground
      V c=f.eye+f.forward*1.5f+f.right*.72f;f.box(c,f.right*.12f,f.up*.09f,f.forward*.09f,{120,130,141},Frame::SOLID);
    }
    f.raster();return Result{f.image,f.depth,f.fabricPixels(),f.tris.size()};
  };
  auto flat=render(false,false,true,false),disabled=render(false,true,true,false),active=render(true,true,true,false),repeat=render(true,true,true,false),dark=render(true,true,false,false),dark0=render(false,false,false,false);
  assert(flat.image==disabled.image&&flat.depth==disabled.depth);assert(active.depth==disabled.depth&&active.depth==repeat.depth&&active.image==repeat.image);assert(dark.image==dark0.image&&dark.depth==dark0.depth&&dark.reads==0);assert(disabled.reads==0);if(bank)assert(active.reads>0);else assert(active.reads==0);
  uint64_t changed=0,background=0;for(size_t j=0;j<active.image.size();++j)if(active.image[j]!=disabled.image[j]){++changed;if(active.depth[j]==0)++background;}assert(background==0&&((changed>0)==bank));
  totalChanged+=changed;totalReads+=active.reads;totalPixels+=active.image.size();
  if(bank)ppm(("proof/material-"+std::to_string(i)+".ppm").c_str(),active,f.width,f.height);
  // Close-up of the same actual simulated chart near its anchored corner,
  // not a larger invented texture or resized whole-frame image.
  const V site=O+rugid_fabric_frame::toV(w.verts[2*side+2].p);f.eye=site+V{.04f,.205f,.04f};f.forward=(site-f.eye).normal();f.right=f.forward.side().normal();f.up=cross(f.right,f.forward).normal();f.focus=900;
  auto m0=render(false,true,true,true),m1=render(true,true,true,true);
  assert(m0.depth==m1.depth);uint64_t macro=0;for(size_t j=0;j<m0.image.size();++j)macro+=m0.image[j]!=m1.image[j];assert((macro>0)==bank);
  if(bank)ppm(("proof/macro-"+std::to_string(i)+".ppm").c_str(),m1,f.width,f.height);
  std::cout<<"weave="<<i<<" neural_accepted="<<neuralAccept<<" native_faces="<<w.faces.size()<<" submitted_tris="<<active.tris<<" active_reads="<<active.reads<<" changed="<<changed<<" macro_changed="<<macro<<" exact_disabled=1 depth_exact=1 repeat_exact=1 luminar_off_exact=1\n";
 }
 std::cout<<"total_changed="<<totalChanged<<" samples="<<totalReads<<" exact_comparison_pixels="<<totalPixels<<"\n";
}

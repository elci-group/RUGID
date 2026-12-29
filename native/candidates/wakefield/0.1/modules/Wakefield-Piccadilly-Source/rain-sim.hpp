#pragma once
#include "wakefield.hpp"
namespace wf=rugid::wakefield;
// Physical source film is synchronised to district simulation's ten-Hz actor samples.
// 72 x 72m local scenario; no claim of surveyed microgrades.
class RainSim{
public:
 wf::Grid grid{WakeVisual::nx,WakeVisual::nz,WakeVisual::dx,WakeVisual::ox,WakeVisual::oz};
 struct Drop{V p;float speed,volume;uint32_t seed;};
 struct Body{uint32_t id;V p,v;float radius,depth,drag;};
 std::vector<Drop> drops;std::vector<Body> bodies;float elapsed=0;double rainVolume=0;
 static constexpr float fall=10.5f, rainRate=35.f/3600000.f;
 static uint32_t hash(uint32_t v){v^=v>>16;v*=0x7feb352du;v^=v>>15;v*=0x846ca68bu;return v^(v>>16);}
 static float rand(uint32_t x){return float(hash(x)&0xffffff)/16777216.f;}
 RainSim(){
  // Film precondition: glistening surfaces after sustained rain, shallow local
  // basins; actual water volume is tracked from these initial samples onward.
  for(int z=0;z<WakeVisual::nz;z++)for(int x=0;x<WakeVisual::nx;x++){
   auto &c=grid.at(x,z);float X=WakeVisual::ox+(x+.5f)*WakeVisual::dx,Z=WakeVisual::oz+(z+.5f)*WakeVisual::dx;
   float street=(Z>-14.f&&Z<28.f)?0.f:.012f;
   float channel=.0015f*sinf(X*.45f)+.0018f*cosf(Z*.7f)+.0034f*cosf(X*.16f+Z*.22f);
   c.b=street+channel;c.h=std::max(0.f,.0025f-float(c.b));c.mx=0;c.mz=0;
  }
  constexpr unsigned count=2400;float area=WakeVisual::nx*WakeVisual::nz*WakeVisual::dx*WakeVisual::dx;
  for(unsigned i=0;i<count;i++){uint32_t s=hash(999+i);float vs=6.7f+rand(s+35)*1.8f;drops.push_back({{WakeVisual::ox+rand(s)*72,rand(s+1)*fall,WakeVisual::oz+rand(s+2)*72},vs,rainRate*area*fall/(count*vs),s});}
 }
 double mass()const{double m=0;for(int z=0;z<WakeVisual::nz;z++)for(int x=0;x<WakeVisual::nx;x++)m+=const_cast<wf::Grid&>(grid).at(x,z).h*WakeVisual::dx*WakeVisual::dx;return m;}
 int simTicks=0;
 void step(double dt){
  grid.clearObjects(); for(auto &b:bodies) assert(grid.addObject({b.id,b.p.x,b.p.z,b.v.x,b.v.z,b.radius,b.depth,b.drag,0}));
  for(auto&d:drops){
   d.p.y-=float(dt)*d.speed;
   if(d.p.y<0){if(grid.addRain(d.p.x,d.p.z,d.volume,.55))rainVolume+=d.volume;d.p.y+=fall;d.seed=hash(d.seed+17);d.p.x=WakeVisual::ox+72*rand(d.seed);d.p.z=WakeVisual::oz+72*rand(d.seed+2);}
  }
  assert(grid.step(dt));elapsed+=float(dt);simTicks++;
 }
 void updateVisual(){
  for(int z=0;z<WakeVisual::nz;z++)for(int x=0;x<WakeVisual::nx;x++){
   auto s=grid.sample(WakeVisual::ox+(x+.5)*WakeVisual::dx,WakeVisual::oz+(z+.5)*WakeVisual::dx);
   auto&d=wakeVisual.samples[z*WakeVisual::nx+x];d={float(s.depth),float(s.slopeX),float(s.slopeZ),float(s.velocityX),float(s.velocityZ)};
  }
 }
 unsigned drawRain(Frame&f)const{
  unsigned n=0;
  for(auto&d:drops){
   V p=d.p+V{0,.12f,0};if(!f.visible(p,.18f,55))continue;
   float dist=(p-f.eye).length();if(dist<1.f)continue;
   V direction=V{.06f,-1,.035f},b=p-direction*(d.speed/35.f),e=f.right*(.008f+.00013f*dist),col={143,165,184};
   f.tri({f.camera(p-e),0,0,col},{f.camera(b),1,0,col*.63f},{f.camera(p+e),0,1,col},130);n++;
  }
  return n;
 }
};

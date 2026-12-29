#pragma once
#include "rugid-fabric.hpp"
// RUGID Frame adapter: stable chart coordinates, native depth and clipping,
// no retopology or replacement shader pipeline.
namespace rugid_fabric_frame{
inline V toV(rugid_fabric::Vec p){return{float(p.x),float(p.y),float(p.z)};}
inline V swatch(rugid_fabric::Weave w){switch(w){
 case rugid_fabric::Weave::Plain:return{153,183,219};
 case rugid_fabric::Weave::Twill:return{174,133,83};
 case rugid_fabric::Weave::Knit:return{97,154,148};
 case rugid_fabric::Weave::Canvas:return{162,151,113};
 }return{140,140,140};}
inline size_t submit(Frame& f,const rugid_fabric::World& sim,V origin,bool native=true){
 size_t count=0;for(const auto& t:sim.faces){
  auto& p=sim.panels[t.panel];auto& m=p.material;
  V a=origin+toV(sim.verts[t.a].p),b=origin+toV(sim.verts[t.b].p),c=origin+toV(sim.verts[t.c].p);
  V n=cross(b-a,c-a).normal();if(n.dot(f.eye-a)<0)n=n*-1.f;
  const V l=(V{-.43f,.84f,.32f}).normal();float light=.52f+.48f*max(0.f,n.dot(l));
  V col=swatch(m.weave)*light;
  auto v=[&](unsigned k,V pos){const auto&q=sim.verts[k];return Point{f.camera(pos),float(q.u/m.pitchU),float(q.vv/m.pitchV),col};};
  f.tri(v(t.a,a),v(t.b,b),v(t.c,c),native?6000+int(m.weave):Frame::SOLID,0);++count;
 }return count;
}
}

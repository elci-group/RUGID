#pragma once
// Bounded pose-derived direct shadow test. No cached static/light modification.
#include "luminar.hpp"
namespace teef_luminar {
struct LiveCapsule {V a{},b{};float radius=0;uint32_t owner=0;};
inline float segmentDistance2(V a,V b,V c,V d){
 // Closest two finite segments, including parallel/point degeneracies.
 const V u=b-a,v=d-c,w=a-c;const float A=u.dot(u),B=u.dot(v),C=v.dot(v),D=u.dot(w),E=v.dot(w);
 float s=0,t=0;const float det=A*C-B*B;
 if(A<=1e-12f&&C<=1e-12f)return w.dot(w);
 if(A<=1e-12f)t=clamp(E/C);
 else if(C<=1e-12f)s=clamp(-D/A);
 else{
  if(det>1e-8f*A*C)s=clamp((B*E-C*D)/det);
  t=(B*s+E)/C;
  if(t<0){t=0;s=clamp(-D/A);}else if(t>1){t=1;s=clamp((B-D)/A);}
 }
 const V x=w+u*s-v*t;return x.dot(x);
}
struct LiveOccluders {
 static constexpr size_t maxActors=32, maxCapsules=maxActors*15;
 std::array<LiveCapsule,maxCapsules> capsules{};
 size_t count=0,actors=0,overflow=0;
 bool add(uint32_t owner,V a,V b,float r){if(count>=maxCapsules){++overflow;return false;}capsules[count++]={a,b,r,owner};return true;}
 template<class Pose>void person(uint32_t owner,const Pose&p,float bulk=1.f,float leg=1.f){
   if(actors==maxActors){++overflow;return;}++actors;
   add(owner,p.pelvis,p.chest,.185f*bulk);add(owner,p.chest,p.neck,.118f*bulk);add(owner,p.neck+p.up*.045f,p.neck+p.up*.18f,.102f);
   for(int k=0;k<2;++k){auto h=p.arms[k],f=p.legs[k];
    add(owner,h[0],h[1],.071f*bulk);add(owner,h[1],h[2],.055f);add(owner,h[2],h[2]+(h[2]-h[1]).normal()*.080f,.041f);
    add(owner,f[0],f[1],.093f*leg);add(owner,f[1],f[2],.068f*leg);add(owner,f[2]-p.up*.045f,f[2]+p.forward*.12f-p.up*.045f,.059f);
   }
 }
 bool blocks(V source,V receiver,uint32_t owner,unsigned&tested)const{
   const V ray=receiver-source;float len=ray.length();if(len<.025f)return false;
   V a=source+ray*(.01f/len),b=receiver-ray*(.01f/len);
   for(size_t i=0;i<count;++i){const auto&c=capsules[i];if(owner&&c.owner==owner)continue;float r=c.radius;
    // Conservative broadphase; ray segment finite, actor pose evaluated every frame.
    if(max(a.x,b.x)<min(c.a.x,c.b.x)-r||min(a.x,b.x)>max(c.a.x,c.b.x)+r||max(a.y,b.y)<min(c.a.y,c.b.y)-r||min(a.y,b.y)>max(c.a.y,c.b.y)+r||max(a.z,b.z)<min(c.a.z,c.b.z)-r||min(a.z,b.z)>max(c.a.z,c.b.z)+r)continue;
    ++tested;if(segmentDistance2(a,b,c.a,c.b)<=r*r)return true;
   }return false;
 }
};
static_assert(sizeof(LiveOccluders)<16*1024,"live direct shadow budget");
}

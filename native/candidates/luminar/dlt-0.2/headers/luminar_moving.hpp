#pragma once
#include "luminar.hpp"

namespace teef_luminar {
// Physical-source prototype. Moving emitters are never written to StaticCache.
struct MovingEmitter {
 V source{}, facing{}, colour{};
 float radius=0,strength=0;
 bool directional=false;
 static MovingEmitter headlamp(V bikeGround,V facing){
    const V axis=V{facing.x,0,facing.z}.normal();
    return {bikeGround+axis*.81f+Y*.97f,axis,{.87f,1.11f,1.23f},30.f,1.52f,true};
 }
 static MovingEmitter siren(V bikeGround,float t){
    return {bikeGround+Y*1.31f,{},{.04f,.44f,1.8f},13.f,.70f+.29f*sinf(18*t),false};
 }
 float incident(V receiver)const{
    const V ray=receiver-source;
    const float r2=ray.dot(ray);
    if(r2>=radius*radius)return 0;
    const float weight=1-r2/(radius*radius);
    if(!directional)return strength*weight*weight;
    const float along=ray.dot(facing);
    if(along<=.1f)return 0;
    const float cross=ray.dot(facing.side());
    const float angular=clamp(1.23f-fabsf(cross)/(1.2f+.326f*along));
    // Smooth beam taper, physically attached origin, preserved stylized energy curve.
    const float fall=clamp((along-.1f)*.63f)*clamp(1-along/radius)*angular;
    return strength*fall*fall;
 }
};
struct MovingStats {unsigned tested=0,blocked=0,visible=0,budgetExhausted=0;};
struct MovingField {
 static constexpr size_t maximumEmitters=5;
 static constexpr unsigned rayLimit=4096;
 std::array<MovingEmitter,maximumEmitters> emitters{};
 unsigned count=0;
 MovingStats stats;
 void add(MovingEmitter e){if(count<emitters.size())emitters[count++]=e;}
 V evaluate(const Park& w,V at,V eye,int material){
    V result{};
    const V p=at+Y*.15f;
    for(unsigned i=0;i<count;i++){
       const auto& e=emitters[i];const float incoming=e.incident(p);
       if(incoming<=0)continue;
       if(stats.tested==rayLimit){++stats.budgetExhausted;continue;}
       ++stats.tested;
       if(shadow(w,p,e.source)){++stats.blocked;continue;}
       ++stats.visible;
       float highlight=0;
       if(material==0||material==4||material==5||material==6){
          const V n=V{w.base(at.x-1.f,at.z)-w.base(at.x+1.f,at.z),2.f,
                      w.base(at.x,at.z-1.f)-w.base(at.x,at.z+1.f)}.normal();
          const V viewToSource=(e.source-p).normal(), viewToEye=(eye-p).normal();
          const V half=(viewToSource+viewToEye).normal();
          const float front=clamp(half.dot(n));
          const float spec=sq(sq(front));
          highlight=(material==6?.36f*spec*spec:.19f*spec);
       }
       result=result+e.colour*(incoming*(1+highlight));
    }
    return result;
 }
};
}

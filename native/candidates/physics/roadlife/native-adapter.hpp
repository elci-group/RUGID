#pragma once
#include "roadkill-persistence.hpp"
#include "fox-native.hpp"
// Requires native engine V already defined. This adapter does not modify the game
// loop; caller supplies canonical 120Hz actor transforms and commits returned reaction.
namespace teef_roadlife {
inline Vec fromNative(V p){return {p.x,p.y,p.z};}
inline V toNative(Vec p){return {float(p.x),float(p.y),float(p.z)};}
struct NativeReaction{bool contact=false;V vehicleVelocity{},animalVelocity{};uint64_t event=0;};
struct Adapter{
 World population;FoxBank fox;
 bool beginTick(uint64_t tick){return population.advance(tick);}
 bool actorPose(uint64_t id,V centre,V velocity,uint64_t tick){return population.setLivingPose(id,fromNative(centre),fromNative(velocity),tick);}
 bool admitFox(const char*path){return fox.load(path,population.assets);}
 NativeReaction contact(uint64_t id,uint64_t vehicle,uint32_t cell,V previous,V current,V velocity,V half,double yaw,double mass,bool qualifiedGameOutcome){
  Traffic t;t.id=vehicle;t.cell=cell;t.before=fromNative(previous);t.after=fromNative(current);t.velocity=fromNative(velocity);t.half=fromNative(half);t.yaw=yaw;t.mass=mass;t.bodyOutcomeQualified=qualifiedGameOutcome;
  auto q=population.collide(id,t,Authority::Physical);return {q.accepted,toNative(q.vehicleVelocity),toNative(q.animalVelocity),q.event};
 }
 bool backgroundMinute(uint64_t minute){return population.minute(minute);}
 QueryResult observation(uint64_t id,Visibility view)const{return population.observe(id,view);}
 template<class Emit>bool draw(uint64_t id,Emit&& emit)const{auto i=population.animals.find(id);if(i==population.animals.end())return false;return fox.forEach(i->second,population.assets,emit);}
};
}

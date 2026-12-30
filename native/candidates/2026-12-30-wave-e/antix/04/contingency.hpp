#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <cmath>
#include <stdexcept>
namespace antix {
enum class Outcome { Pending, Success, Failure };
struct Ticket {
 int id=-1; Outcome outcome=Outcome::Pending; bool ready=false,feasible=false;
 uint64_t generation=0,triggerState=0,sceneKey=0; int triggerTick=-1,finishTicks=0;
 double effort=0;
};
struct ObservationGate { Outcome outcome=Outcome::Pending;uint64_t generation=0,state=0,sceneKey=0;int tick=-1; };
// The live observer supplies evidence. Forecast success never authorizes action by itself.
inline std::optional<int> chooseContinuation(const std::array<Ticket,4>&tickets,const ObservationGate&o){
 if(o.outcome==Outcome::Pending||!o.generation||o.tick<0)return {};
 const Ticket*best=nullptr;
 for(const auto&t:tickets){
  if(t.id<0||t.id>=4||!t.ready||!t.feasible||t.outcome!=o.outcome||t.generation!=o.generation||t.triggerState!=o.state||t.sceneKey!=o.sceneKey||t.triggerTick!=o.tick||t.finishTicks<=0||!std::isfinite(t.effort)||t.effort<0)continue;
  if(!best||t.finishTicks<best->finishTicks||(t.finishTicks==best->finishTicks&&(t.effort<best->effort||(t.effort==best->effort&&t.id<best->id))))best=&t;
 }
 if(!best)return {};
 return best->id;
}
}

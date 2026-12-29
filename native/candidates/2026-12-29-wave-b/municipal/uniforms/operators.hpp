#pragma once
// TEEF / RUGID opt-in native municipal actor contract. No real-world operating instructions.
// Inputs are authoritative simulation observations, not self-attested NPC requests.
#include <array>
#include <cstdint>
#include <cmath>
namespace municipal {
enum class Role: uint8_t { Refuse, Recycling, FoodWaste, StreetClean, Grounds, Highway, MaintVan, Parking, Bus, CivicSupport, Count };
enum class Vehicle : uint8_t { RCV26Trade, RCV26Split, RCV18Comparator, Sweeper, GroundsVan, CageTipper, MaintenanceVan, PatrolVan, PublicBus, CivicVan, DriverlessRail, Cable, Count };
enum class Phase : uint8_t { Driving, ParkedCab, Exiting, OutTask, Returning, OffShift };
enum class Task : uint8_t { None, Collection, Recycling, FoodCollection, Sweeping, GroundsCare, RoadCare, Maintenance, PublicAssistance, PassengerAssist, CivicSupport };
enum class Decision : uint8_t { Applied, Held, Invalid };
using Id=uint64_t;
struct Spec {Role role; const char* wardrobe; const char* roadway; Task task; bool roadsideKit;};
constexpr std::array<Spec,10> specs{{
 {Role::Refuse,"MU01","MU01",Task::Collection,true},
 {Role::Recycling,"MU02","MU02",Task::Recycling,true},
 {Role::FoodWaste,"MU03","MU03",Task::FoodCollection,true},
 {Role::StreetClean,"MU04","MU04",Task::Sweeping,true},
 {Role::Grounds,"MU05","MU05-R",Task::GroundsCare,true},
 {Role::Highway,"MU06","MU06",Task::RoadCare,true},
 {Role::MaintVan,"MU07","MU07-R",Task::Maintenance,true},
 {Role::Parking,"MU08","MU08-R",Task::PublicAssistance,true},
 {Role::Bus,"MU09","MU09-R",Task::PassengerAssist,true},
 {Role::CivicSupport,"MU10","MU10-R",Task::CivicSupport,true},
}};
constexpr bool valid(Role r) {return unsigned(r)<specs.size();}
constexpr bool allowed(Vehicle v,Role r){
 switch(v){
 case Vehicle::RCV26Trade:return r==Role::Refuse;
 case Vehicle::RCV26Split:return r==Role::Refuse||r==Role::Recycling;
 case Vehicle::RCV18Comparator:return r==Role::FoodWaste;
 case Vehicle::Sweeper:return r==Role::StreetClean;
 case Vehicle::GroundsVan:return r==Role::Grounds;
 case Vehicle::CageTipper:return r==Role::Highway||r==Role::StreetClean||r==Role::Grounds;
 case Vehicle::MaintenanceVan:return r==Role::MaintVan||r==Role::Highway;
 case Vehicle::PatrolVan:return r==Role::Parking;
 case Vehicle::PublicBus:return r==Role::Bus;
 case Vehicle::CivicVan:return r==Role::CivicSupport;
 default:return false;
 }
}
struct Actor {
 Id actor=0,vehicle=0; Vehicle type=Vehicle::Count; Role role=Role::Count;
 Phase phase=Phase::OffShift; uint32_t taskTicks=0; bool fieldKit=false;
};
struct Observation {
 float speedMps=0; bool parkedSafe=false, brake=false, seatOccupiedBySelf=false, doorPathClear=false;
 bool taskRequested=false, taskSiteValid=false, outsideConfirmed=false, seatPathClear=false, taskComplete=false;
 bool garmentReady=false, roadwayKitReady=false, offShift=false; uint8_t actualUniform=0, availableRoadwayUniform=0; Task assignedTask=Task::None;
 // Simulation garment admission must confirm the exact catalog ID (not arbitrary clothing).
};
struct Output { const char* wardrobe=nullptr; Task task=Task::None; bool mayDrive=false,mayExit=false,mayTask=false,mayBoard=false;};
constexpr uint8_t uniformCode(Role r,bool field){
 const unsigned i=unsigned(r);return !valid(r)?0:uint8_t(i+1+(field&&(i==4||i>=6)?10:0));
}
inline bool uniformMatches(const Actor&a,const Observation&o){return o.garmentReady&&o.actualUniform==uniformCode(a.role,a.fieldKit);}
inline bool fieldAvailable(const Actor&a,const Observation&o){return o.roadwayKitReady&&o.availableRoadwayUniform==uniformCode(a.role,true);}
inline bool stateValid(const Actor&a){
 if(!a.actor||!a.vehicle||!valid(a.role)||!allowed(a.type,a.role)||unsigned(a.phase)>unsigned(Phase::OffShift))return false;
 return (a.phase!=Phase::Exiting&&a.phase!=Phase::OutTask&&a.phase!=Phase::Returning) || a.fieldKit;
}
inline bool stopped(const Observation&o){return std::isfinite(o.speedMps)&&std::abs(o.speedMps)<=0.1f&&o.parkedSafe&&o.brake;}
inline Output output(const Actor&a,const Observation&o){
 if(!stateValid(a))return {};
 const auto&s=specs[unsigned(a.role)];Output p;
 p.wardrobe=a.fieldKit?s.roadway:s.wardrobe;
 if(a.phase==Phase::OffShift||!std::isfinite(o.speedMps)||(o.seatOccupiedBySelf&&o.outsideConfirmed))return p; // retains identity but no work authority
 if(!uniformMatches(a,o) || (a.fieldKit&&s.roadsideKit&&!fieldAvailable(a,o)))return p;
 p.mayDrive=a.phase==Phase::Driving&&o.seatOccupiedBySelf;
 p.mayExit=a.phase==Phase::Exiting&&stopped(o)&&o.doorPathClear&&o.seatOccupiedBySelf;
 p.mayBoard=a.phase==Phase::Returning&&stopped(o)&&o.seatPathClear&&o.outsideConfirmed&&!o.seatOccupiedBySelf;
 p.mayTask=a.phase==Phase::OutTask&&stopped(o)&&o.outsideConfirmed&&o.taskSiteValid&&o.assignedTask==s.task;
 if(p.mayTask)p.task=s.task;
 return p;
}
// Reject arbitrary identities or unsupported vehicle bindings. Route planner supplies stable ID.
inline Decision bind(Actor&a, Id id, Id v,Vehicle cls,Role role,bool verifiedVehicle,uint8_t observedUniform,bool seated){
 if(a.actor||!id||!v||!verifiedVehicle||!seated||!valid(role)||!allowed(cls,role)||observedUniform!=uniformCode(role,false))return Decision::Invalid;
 a={id,v,cls,role,Phase::Driving,0,false};return Decision::Applied;
}
inline Decision advance(Actor&a,const Observation&o){
 if(!stateValid(a)||!std::isfinite(o.speedMps)||(o.seatOccupiedBySelf&&o.outsideConfirmed)||unsigned(o.assignedTask)>unsigned(Task::CivicSupport))return Decision::Invalid;
 const auto&s=specs[unsigned(a.role)];const auto old=a.phase;const bool safe=stopped(o);
 if(!uniformMatches(a,o))return Decision::Held;
 if(a.phase==Phase::OffShift)return Decision::Held;
 switch(a.phase){
 case Phase::Driving:
   if(safe&&o.seatOccupiedBySelf) a.phase=Phase::ParkedCab;
   break;
 case Phase::ParkedCab:
   if(!safe)break; // never authorize propulsion from stale parked state
   if(o.offShift&&o.seatOccupiedBySelf){a.phase=Phase::OffShift;break;}
   if(o.taskRequested&&o.taskSiteValid&&o.assignedTask==s.task&&o.seatOccupiedBySelf&&o.doorPathClear&&(!s.roadsideKit||fieldAvailable(a,o))){
      a.fieldKit=true;a.phase=Phase::Exiting;a.taskTicks=0;
   }else if(!o.taskRequested&&o.seatOccupiedBySelf){a.phase=Phase::Driving;a.fieldKit=false;}
   break;
 case Phase::Exiting:
   if(safe&&o.outsideConfirmed&&!o.seatOccupiedBySelf&&(!s.roadsideKit||fieldAvailable(a,o)))a.phase=Phase::OutTask;
   break;
 case Phase::OutTask:
   if(safe&&o.outsideConfirmed&&o.taskSiteValid&&o.assignedTask==s.task&&(!s.roadsideKit||fieldAvailable(a,o))){
      if(a.taskTicks<UINT32_MAX)++a.taskTicks;
      if(o.taskComplete&&a.taskTicks>=2&&o.seatPathClear)a.phase=Phase::Returning;
   }
   break;
 case Phase::Returning:
   if(safe&&o.seatPathClear&&o.seatOccupiedBySelf&&!o.outsideConfirmed&&(!s.roadsideKit||fieldAvailable(a,o))){
     a.phase=Phase::ParkedCab;a.fieldKit=false;a.taskTicks=0;
   }
   break;
 case Phase::OffShift:break;
 }
 return a.phase!=old?Decision::Applied:Decision::Held;
}
}

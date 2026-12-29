#include "bindings.hpp"
#include <cassert>
#include <iostream>
#include <cstring>
#include <limits>
using namespace municipal;
int main(){
 unsigned checks=0,accepted=0,blocked=0;auto ck=[&](bool b){assert(b);++checks;};
 for(unsigned v=0;v<unsigned(Vehicle::Count);++v)for(unsigned r=0;r<unsigned(Role::Count);++r){
  Actor a;Vehicle k=Vehicle(v);Role role=Role(r);bool yes=allowed(k,role);
  ck((bind(a,1+r,500+v,k,role,true,uniformCode(role,false),true)==Decision::Applied)==yes);
  if(!yes){++blocked;continue;}++accepted;
  Observation o;o.garmentReady=true;o.actualUniform=uniformCode(role,false);o.seatOccupiedBySelf=true; o.speedMps=6;
  ck(output(a,o).mayDrive);ck(!output(a,o).mayExit);
  o.parkedSafe=true;o.brake=true;ck(advance(a,o)==Decision::Held);
  o.speedMps=0;ck(advance(a,o)==Decision::Applied);ck(a.phase==Phase::ParkedCab);
  o.taskRequested=true;o.taskSiteValid=true;o.doorPathClear=true;o.assignedTask=specs[r].task;
  ck(advance(a,o)==Decision::Held);ck(!output(a,o).mayExit); // missing roadside wardrobe
  o.roadwayKitReady=true;o.availableRoadwayUniform=uniformCode(role,true);ck(advance(a,o)==Decision::Applied);ck(a.phase==Phase::Exiting);
  o.actualUniform=99;ck(!output(a,o).mayExit);ck(advance(a,o)==Decision::Held);o.actualUniform=uniformCode(role,true);
  ck(output(a,o).mayExit&&!output(a,o).mayDrive);ck(!std::strcmp(output(a,o).wardrobe,specs[r].roadway));
  o.seatOccupiedBySelf=false;o.outsideConfirmed=true;ck(advance(a,o)==Decision::Applied);
  ck(output(a,o).mayTask&&output(a,o).task==specs[r].task);
  o.speedMps=2;ck(!output(a,o).mayTask);ck(advance(a,o)==Decision::Held);o.speedMps=0;
  o.taskComplete=true;o.seatPathClear=true;ck(advance(a,o)==Decision::Held);ck(advance(a,o)==Decision::Applied);
  ck(output(a,o).mayBoard&&!output(a,o).mayDrive);o.seatOccupiedBySelf=true;o.outsideConfirmed=false;
  ck(advance(a,o)==Decision::Applied);ck(a.phase==Phase::ParkedCab&&!a.fieldKit);o.actualUniform=uniformCode(role,false);
  ck(!std::strcmp(output(a,o).wardrobe,specs[r].wardrobe));
  ck(a.actor==1+r&&a.vehicle==500+v);o.taskRequested=false;
  ck(advance(a,o)==Decision::Applied);ck(output(a,o).mayDrive);
  o.garmentReady=false;ck(!output(a,o).mayDrive);ck(advance(a,o)==Decision::Held);o.garmentReady=true;
  o.speedMps=std::numeric_limits<float>::quiet_NaN();ck(advance(a,o)==Decision::Invalid);
 }
 // Exhaustive observation states for each valid role and phase: safety and wardrobe invariant.
 uint64_t states=0;
 for(unsigned v=0;v<unsigned(Vehicle::Count);++v)for(unsigned r=0;r<unsigned(Role::Count);++r)if(allowed(Vehicle(v),Role(r)))
 for(unsigned ph=0;ph<6;++ph)for(unsigned mask=0;mask<2048;++mask){
  Actor a{1,2,Vehicle(v),Role(r),Phase(ph),0,ph>=2&&ph<=4};Observation o;
  o.speedMps=(mask&1)?0.f:5.f;o.parkedSafe=mask&2;o.brake=mask&4;o.seatOccupiedBySelf=mask&8;o.doorPathClear=mask&16;o.taskRequested=mask&32;
  o.taskSiteValid=mask&64;o.outsideConfirmed=mask&128;o.seatPathClear=mask&256;o.garmentReady=mask&512;o.roadwayKitReady=mask&1024;o.assignedTask=specs[r].task;o.actualUniform=uniformCode(Role(r),a.fieldKit);o.availableRoadwayUniform=uniformCode(Role(r),true);
  const auto p=output(a,o);if(p.mayDrive)ck(ph==0&&o.seatOccupiedBySelf&&o.garmentReady);
  if(p.mayExit||p.mayTask||p.mayBoard)ck(stopped(o)&&o.roadwayKitReady&&o.garmentReady);
  if(p.mayTask)ck(ph==3&&o.outsideConfirmed&&o.taskSiteValid);
  if(p.mayBoard)ck(ph==4&&o.seatPathClear);
  ck(!(p.mayDrive&&(p.mayExit||p.mayTask||p.mayBoard)));
  const auto id=a.actor,veh=a.vehicle;auto b=a;const auto d=advance(a,o),e=advance(b,o);
  ck(d==e&&a.phase==b.phase&&a.fieldKit==b.fieldKit&&a.taskTicks==b.taskTicks&&a.actor==id&&a.vehicle==veh);
  ck(stateValid(a));++states;
 }
 Actor a;ck(bind(a,1,2,Vehicle::PublicBus,Role::Bus,false,9,true)==Decision::Invalid);
 ck(bind(a,1,2,Vehicle::PublicBus,Role::Bus,true,1,true)==Decision::Invalid);
 ck(bind(a,1,2,Vehicle::DriverlessRail,Role::Bus,true,9,true)==Decision::Invalid);
 for(const auto&pin:fleetPins){
  Role rr=pin.kind==Vehicle::RCV26Trade||pin.kind==Vehicle::RCV26Split?Role::Refuse:pin.kind==Vehicle::RCV18Comparator?Role::FoodWaste:pin.kind==Vehicle::MaintenanceVan?Role::MaintVan:Role::CivicSupport;
  Actor p;ck(bindAsset(p,1,2,pin.kind,rr,pin.sha,false,uniformCode(rr,false),true)==Decision::Invalid);
  ck(bindAsset(p,1,2,pin.kind,rr,pin.sha,true,uniformCode(rr,false),true)==Decision::Applied);
  Actor q;ck(bindAsset(q,1,2,pin.kind,rr,"unverified",true,uniformCode(rr,false),true)==Decision::Invalid);
 }
 Actor q;ck(bindAsset(q,1,2,Vehicle::PublicBus,Role::Bus,"8ecd00a22c55ace2769349ebfbaf966ff48a56770cd8b3af4271c13",true,9,true)==Decision::Invalid);
 std::cout<<"admitted role/vehicle pairs "<<accepted<<" ; denied "<<blocked<<" ; exhaustive states "<<states<<" ; assertions "<<checks<<"\n";
}

#include <cassert>
#include "render.hpp"
#include "east_terrain.hpp"
#include "route-surfaces.hpp"
#include "race.hpp"
#include <chrono>
#include <iostream>
#include <iomanip>
#include <cstring>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
struct GroundSample{double h;int role;bool valid;double gripScale=1.;};
unsigned checks=0;
void check(bool pass,const char*why,int i){++checks;if(!pass){std::cerr<<"FAIL "<<why<<" tick "<<i<<" check "<<checks<<"\n"; std::abort();}}
int main(int argc,char**argv){
 using namespace race;using R=TxRangeExtender;
 std::string mode=argc>1?argv[1]:"mapped";
 bool map=mode=="mapped",park=mode=="hysteresis",empty=mode=="empty",noFuel=mode=="no-fuel",
  full=mode=="full",fault=mode=="fault",ev=mode=="pure-ev",deplete=mode=="deplete";
 check(map||park||empty||noFuel||full||fault||ev||deplete,"known fixture",0);
 teef_east::TerrainLayer terrain("assets/route-terrain.tld");RouteSurfaces surfaces;Course c;
 check(terrain.ready&&surfaces.load("assets",terrain)&&c.load("course.txt"),"actual course",0);
 unsigned long long role31=0,allGround=0;
 auto ground=[&](V p){auto q=terrain.sample(p);int role=surfaces.roleAt(p);++allGround;role31+=role==31;return GroundSample{q.valid?(role>=0?surfaces.level(p,role,terrain):q.h):0.,role,q.valid};};
 const char*sha="8c800fc40fa3941c5d417f6608475e11da2947ce6451a0e61030e11790a62348";
 Vehicle v;v.setup(c,ground(c.p[0]).h);
 Vehicle before=v;
 check(!v.configureTaxiTX2017Rex("bad",.2,32.4)&&!memcmp(&v,&before,sizeof v),"wrong source atomic",0);
 check(!v.configureTaxiTX2017Rex(sha,.2,36.01)&&!memcmp(&v,&before,sizeof v),"tank overflow atomic",0);
 check(!v.configureTaxiTX2017Rex(sha,NAN,32.4)&&!memcmp(&v,&before,sizeof v),"nonfinite SOC atomic",0);
 check(!v.configureTaxiTX2017Rex(sha,.2,NAN)&&!memcmp(&v,&before,sizeof v),"nonfinite fuel atomic",0);
 double soc=empty||noFuel||deplete?0.:full?1.:park?.1999:.18;
 double fuel=noFuel?0.:deplete?.001:32.4;
 check(v.configureTaxiTX2017Rex(sha,soc,fuel)&&v.initialise(ground),"exact-source RX opt-in",0);
 check(v.mass==2305&&v.bus.stored==soc*v.bus.capacity,"no driver or fuel mass double count",0);
 auto refuse=[&](InputCmd in,auto sample){Vehicle b=v;check(!v.advance(in,c,sample)&&!memcmp(&b,&v,sizeof v),"transaction rollback",v.ticks);};
 refuse({0.,NAN,0.,1},ground); unsigned hub=0;
 auto invalid=[&](V p){auto q=ground(p);if(++hub==4)q.gripScale=NAN;return q;};refuse({0.,.3,0.,1},invalid);
 check(v.rex.ticks==0&&v.rex.fuelSpentJ==0&&v.rex.starts==0,"invalid step cannot start/burn",0);
 { Vehicle tampered=v;tampered.bus.sourceOfferJ=1.;Vehicle b=tampered;
   check(!tampered.advance({0.,.3,0.,1},c,ground)&&!memcmp(&tampered,&b,sizeof b),"external DC source injection refused",0);
   tampered=before;check(tampered.configureTaxiTX2017(sha,.2)&&tampered.initialise(ground),"legacy EV guard setup",0);
   tampered.bus.sourceOfferJ=1.;b=tampered;
   check(!tampered.advance({0.,.3,0.,1},c,ground)&&!memcmp(&tampered,&b,sizeof b),"legacy EV DC injection refused",0);
 }
 Vehicle control=before;
 if(ev){check(v.rex.setPolicy(R::Policy::PureEV),"EV mode",0);check(control.configureTaxiTX2017(sha,soc)&&control.initialise(ground),"EV reference",0);}
 auto oldPolicy=v.rex.policy;check(!v.rex.setPolicy(static_cast<R::Policy>(99))&&v.rex.policy==oldPolicy,"invalid policy",0);
 // Full-SOC brake fixture: physical initial wheel speeds, no source running.
 if(full){v.U=5.;for(auto&w:v.omega)w=5./v.bus.rad;}
 const int limit=map?36000:park?30000:full||ev?4800:6000;
 double mxBusResidual=0,mxFuelResidual=0,mxPower=0,mxCharge=0,mxShaft=0,mxForce=0,mxWheel=0,mxSpeed=0,mxRamp=0;
 unsigned directTicks=0,packTicks=0,regenAndPackTicks=0,zeroFuelTicks=0,faultTicks=0,faultStarts=0,postFaultStarts=0,offAfterHigh=0,evEqualTicks=0,noGenStartTicks=0;
 std::cout<<"tick,phase,starts,stops,soc,storedJ,fuelRemainingJ,fuelSpentJ,sourceOfferJ,sourceDirectJ,sourcePackJ,regenJ,shaftW,generatorElectricalJ,generatorHeatJ,packDrawJ,packChargeJ,driveWheelJ,speed,brakeHeatJ\n";
 double prevShaft=0,prevFuel=v.rex.fuelJ;unsigned prevStarts=0;
 for(int i=0;i<limit;i++){
  auto &r=v.rex;auto &b=v.bus;
  if(fault&&i==1200){check(r.phase==R::Phase::Running&&r.totalElectricalJ>0.,"fault while live",i);check(r.setFault(true),"fault latch",i);faultStarts=r.starts;}
  if(fault&&i==2400){check(r.setFault(false),"explicit fault clear",i);postFaultStarts=r.starts;}
  auto input=v.autopilot(c);
  if(park){input={0.,0.,.8,1};}
  else if(full){input.throttle=0.;input.brake=.75;}
  else if(!map){input.throttle=i<1500?.48:0.;input.brake=i>=1500?.65:0.;}
  auto oldFuel=r.fuelJ,oldStored=b.stored;auto oldDraw=b.cumulativeDischarge,oldCharge=b.cumulativeCharge,oldLoss=b.cumulativeLoss;
  const double oldTotalElec=r.totalElectricalJ,oldHeat=r.totalHeatJ,oldOverhead=r.totalOverheadJ,oldShaftJ=r.totalShaftJ;
  const bool wasFault=r.fault;
  check(v.advance(input,c,ground),"actual native step",i);
  check(v.ticks==i+1&&b.calls==unsigned(i+1)&&r.ticks==unsigned(i+1),"one vehicle, battery and generator commit",i);
  check(b.drive[0]==0.&&b.drive[1]==0.&&b.drive[2]==b.drive[3]&&v.singleForceResidual<1e-6&&v.maxEllipseExcess<1e-8,"rear motor only / single force",i);
  check(std::isfinite(b.stored+r.fuelJ)&&b.stored>=-1e-8&&b.stored<=b.capacity+1e-8&&r.fuelJ>=0.&&r.fuelJ<=prevFuel,"energy and fuel bounds",i);
  const double energyDraw=b.driveWork/(b.gear*b.motor),regen=b.regenWork*b.gear*b.motor,source=b.sourceDirectJ+b.sourcePackJ;
  const double draw=energyDraw-b.sourceDirectJ,charge=regen+b.sourcePackJ,heat=energyDraw-b.driveWork+b.regenWork-regen;
  check(b.sourceDirectJ>=0.&&b.sourcePackJ>=0.&&source<=r.offeredJ+1e-8&&b.sourceDirectJ<=energyDraw+1e-8,"source delivery bound/direct demand",i);
  check(b.sourcePackJ<=std::max(0.,b.maxChargeW*step-regen)+1e-8,"shared charge port priority",i);
  check(std::abs(b.returnedRegenJ-regen)<1e-9&&std::abs((b.cumulativeDischarge-oldDraw)-draw)<1e-7&&std::abs((b.cumulativeCharge-oldCharge)-charge)<1e-7&&std::abs((b.cumulativeLoss-oldLoss)-heat)<1e-7,"pack/regen/drive counters",i);
  check(std::abs((b.stored-oldStored)-(charge-draw))<1e-7,"per-step electrical conservation",i);
  check(std::abs((b.stored-b.initialStored)-(b.cumulativeCharge-b.cumulativeDischarge))<.005,"cumulative pack balance",i);
  const double actualChemical=oldFuel-r.fuelJ;
  const double shaft=source/R::generatorEfficiency;
  check(std::abs((r.totalElectricalJ-oldTotalElec)-source)<1e-7&&std::abs((r.totalShaftJ-oldShaftJ)-shaft)<1e-7,"generator electrical and shaft ledger",i);
  check(std::abs(actualChemical-(shaft/R::shaftEfficiency+r.overheadJ))<1e-6&&std::abs((r.totalHeatJ-oldHeat)-(actualChemical-source))<1e-6&&std::abs((r.totalOverheadJ-oldOverhead)-r.overheadJ)<1e-7,"chemical to electrical plus heat",i);
  check(r.maxBalanceResidualJ<.005&&r.totalHeatJ>=0.&&r.totalElectricalJ<=r.totalShaftJ+1e-7,"cumulative fuel balance",i);
  check(std::abs(r.totalElectricalJ-r.totalDirectJ-r.totalPackJ)<1e-5,"direct+stored no double count",i);
  double shaftW=shaft/step,power=b.driveWork/(step*b.gear);
  check(shaftW<=R::maxShaftW+1e-8&&power<=110000.0001&&charge/step<=45000.0001,"60kW shaft, 110kW motor, 45kW pack scenario caps",i);
  check(shaftW<=prevShaft+R::riseWPerSecond*step+1e-8,"generator upward ramp",i);
  if(r.phase==R::Phase::Starting||r.phase==R::Phase::Off)check(source<1e-8||r.fuelJ==0.,"no output while starting/off",i);
  if(wasFault){check(source==0&&r.fuelJ==oldFuel&&r.starts==faultStarts,"fault cuts source and fuel consumption",i);++faultTicks;}
  if(ev){check(r.fuelJ==oldFuel&&source==0&&r.starts==0,"pure EV suppresses source",i);
    check(control.advance(input,c,ground),"parallel EV reference",i);
    check(control.X==v.X&&control.Z==v.Z&&control.U==v.U&&control.W==v.W&&control.yaw==v.yaw&&control.bus.stored==b.stored&&memcmp(control.omega,v.omega,sizeof v.omega)==0&&memcmp(control.loads,v.loads,sizeof v.loads)==0&&control.bus.cumulativeCharge==b.cumulativeCharge&&control.bus.cumulativeDischarge==b.cumulativeDischarge,"pure EV exact native physical trace",i);++evEqualTicks;}
  if(full||noFuel){check(r.fuelJ==oldFuel&&source==0&&r.starts==0,"no generator needed/available",i);}
  if((empty||deplete)&&i<480){check(source==0.&&b.driveWork==0.,"empty pack startup cannot propel",i);++noGenStartTicks;}
  if(r.fuelJ==0.)++zeroFuelTicks;
  if(park&&r.stops>0&&r.phase==R::Phase::Off&&b.stored/b.capacity>=R::highSoc)++offAfterHigh;
  directTicks+=b.sourceDirectJ>0.;packTicks+=b.sourcePackJ>0.;regenAndPackTicks+=regen>0.&&b.sourcePackJ>0.;
  mxBusResidual=std::max(mxBusResidual,std::abs((b.stored-oldStored)-(charge-draw)));
  mxFuelResidual=std::max(mxFuelResidual,r.maxBalanceResidualJ);
  mxPower=std::max(mxPower,power);mxCharge=std::max(mxCharge,charge/step);mxShaft=std::max(mxShaft,shaftW);
  mxRamp=std::max(mxRamp,shaftW-prevShaft);mxForce=std::max(mxForce,v.singleForceResidual);mxWheel=std::max(mxWheel,b.whResidual);mxSpeed=std::max(mxSpeed,v.speed());
  prevFuel=r.fuelJ;prevShaft=r.lastShaftW;prevStarts=r.starts;
  if(i%24==0||i==limit-1||map&&v.laps>=2)std::cout<<std::setprecision(14)<<i<<','<<unsigned(r.phase)<<','<<r.starts<<','<<r.stops<<','<<b.stored/b.capacity<<','<<b.stored<<','<<r.fuelJ<<','<<r.fuelSpentJ<<','<<r.offeredJ<<','<<b.sourceDirectJ<<','<<b.sourcePackJ<<','<<regen<<','<<shaftW<<','<<r.totalElectricalJ<<','<<r.totalHeatJ<<','<<b.cumulativeDischarge<<','<<b.cumulativeCharge<<','<<b.driveWork<<','<<v.speed()<<','<<b.cumulativeFriction<<'\n';
  if(map&&v.laps>=2)break;
  if(park&&offAfterHigh>=480)break;
 }
 auto&r=v.rex;auto&b=v.bus;
 if(map)check(v.laps>=2&&v.off==0&&v.barrier==0&&directTicks>0&&packTicks>0,"native mapped hybrid two clean laps, active source",v.ticks);
 if(park)check(r.starts==1&&r.stops==1&&offAfterHigh>=480&&directTicks==0&&packTicks>0,"charge to high threshold, stop with pack-only source and off hold",v.ticks);
 if(empty)check(noGenStartTicks==480&&directTicks>0&&mxSpeed>.5&&r.totalElectricalJ>0,"empty pack starts then drives via series electrical bus",v.ticks);
 if(deplete)check(r.fuelJ==0&&zeroFuelTicks>0&&r.totalElectricalJ>0&&r.starts==1&&r.phase==R::Phase::Off,"fractional last fuel tick, no unbacked output",v.ticks);
 if(noFuel)check(b.cumulativeDischarge==0&&r.totalElectricalJ==0,"no fuel/pack no propulsion",v.ticks);
 if(full)check(b.cumulativeCharge==0&&b.cumulativeDischarge==0&&b.cumulativeFriction>0,"full pack friction only",v.ticks);
 if(fault)check(faultTicks==1200&&r.starts>postFaultStarts&&directTicks>0,"fault isolated then restart",v.ticks);
 if(ev)check(evEqualTicks==unsigned(limit),"all pure-EV reference states exact",v.ticks);
 std::cerr<<std::setprecision(14)<<"PASS "<<mode<<" ticks "<<v.ticks<<" checks "<<checks<<" laps "<<v.laps<<" best "<<v.best<<" speed "<<mxSpeed<<" final "<<v.speed()<<" starts "<<r.starts<<" stops "<<r.stops<<" faultTicks "<<faultTicks<<" offHigh "<<offAfterHigh<<" directTicks "<<directTicks<<" packTicks "<<packTicks<<" regenAndPackTicks "<<regenAndPackTicks<<" sourceJ "<<r.totalElectricalJ<<" directJ "<<r.totalDirectJ<<" packJ "<<r.totalPackJ<<" regenJ "<<r.totalRegenJ<<" fuelJ "<<r.fuelSpentJ<<" fuelLeftL "<<r.fuelJ/R::lhvJPerL<<" heatJ "<<r.totalHeatJ<<" shaftMaxW "<<mxShaft<<" chargeMaxW "<<mxCharge<<" motorMaxW "<<mxPower<<" maxRampW "<<mxRamp<<" packResidualJ "<<mxBusResidual<<" fuelResidualJ "<<mxFuelResidual<<" forceResidualNs "<<mxForce<<" wheelResidualJ "<<mxWheel<<" actualRole31Reads "<<role31<<" groundReads "<<allGround<<"\n";
}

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
void check(bool pass,const char*why,int i){++checks;if(!pass){std::cerr<<"FAIL "<<why<<" tick "<<i<<" check "<<checks<<"\n";std::abort();}}
void u16(FILE*f,unsigned n){fputc(n&255,f);fputc((n>>8)&255,f);}
void u32(FILE*f,unsigned n){u16(f,n&65535);u16(f,n>>16);}
void wavhead(FILE*f,unsigned count){fwrite("RIFF",1,4,f);u32(f,36+count*2);fwrite("WAVEfmt ",1,8,f);u32(f,16);u16(f,1);u16(f,1);u32(f,24000);u32(f,48000);u16(f,2);u16(f,16);fwrite("data",1,4,f);u32(f,count*2);}
int main(int argc,char**argv){
 using namespace race;const bool split=argc>1&&std::string(argv[1])=="split";
 teef_east::TerrainLayer terrain("assets/route-terrain.tld");RouteSurfaces surfaces;Course c;
 check(terrain.ready&&surfaces.load("assets",terrain)&&c.load("course.txt"),"actual source course",0);
 auto ground=[&](V p){auto q=terrain.sample(p);int role=surfaces.roleAt(p);return GroundSample{q.valid?(role>=0?surfaces.level(p,role,terrain):q.h):0.,role,q.valid};};
 Vehicle v;v.setup(c,ground(c.p[0]).h);const bool loaded=std::getenv("TEEF_TERRA_DRIVER75")!=nullptr;check((loaded?v.configureMiniDriver75(MiniManualSpec::meshSha256):v.configureMiniManual(MiniManualSpec::meshSha256))&&v.initialise(ground),"native setup",0);
 check(!v.configureGenericBus(.5,true),"mutually exclusive powertrain",0); if(loaded){check(v.mass==1280.,"75 kg gross",0); check(v.wheelSide(0)<0&&v.wheelSide(1)>0,"right-hand coordinate binding",0);}
 auto refuse=[&](InputCmd in,auto sampler,const char*label){Vehicle before=v;check(!v.advance(in,c,sampler),label,0);check(std::memcmp(&before,&v,sizeof(Vehicle))==0,"byte exact rollback",0);};
 refuse({0,NAN,0,1},ground,"nonfinite cmd");refuse({0,.5,0,-1},ground,"unsupported reverse");
 unsigned calls=0;auto invalidFourth=[&](V p){auto q=ground(p);if(++calls==4)q.gripScale=NAN;return q;};
 refuse({0,.3,0,1},invalidFourth,"invalid fourth grip");
 FILE* wav=argc>2?fopen(argv[2],"wb"):nullptr;if(wav)wavhead(wav,12*24000);
 double initialEnergy=.5*Ice::I*v.ice.omega*v.ice.omega;
 double maxR=0,maxCrank=0,minCrank=1e9,maxW=0,minN=1e9,maxN=0,prevEnergy=0,prevPhase=0,maxLongLoad=0,maxLatLoad=0,maxSlip=0,peak=0;unsigned drive=0,brake=0,splitTicks=0,negative=0;
 const int limit=split?20*240:120*240;
 std::cout<<std::fixed<<std::setprecision(12)<<"tick,U,W,yaw,pitch,roll,nFL,nFR,nRL,nRR,engine_rpm,crank,torqueFL,torqueFR,gasJ,frictionJ,clutchHeatJ,wheelJ,clutchResidual,tyreResidual,forceResidual,ellipseResidual,throttle,brake,events\n";
 int i=0;
 for(;i<limit;i++){
  auto input=v.autopilot(c);
  if(split&&i<1200){input.throttle=.65;input.brake=0.;}
  if(split&&i>=1200){input.throttle=0.;input.brake=.65;}
  unsigned hub=0;
  auto sample=[&](V p){auto q=ground(p);if(split&&(hub++%4==0))q.gripScale=.30;return q;};
  check(v.advance(input,c,sample),"actual force step",i);
  const auto&e=v.ice;
  check(e.ticks==unsigned(i+1)&&v.ticks==i+1,"one commit",i);
  check(v.singleForceResidual<1e-6&&v.maxEllipseExcess<1e-8&&v.iceWheelResidual<1e-8,"one momentum and contact ellipse",i);
  check(std::abs(e.lastResidual)<1e-8&&e.clutchHeatJ>=0&&e.gasJ>=0&&e.frictionJ>=0,"passive engine/clutch accounting",i);
  double residual=.5*Ice::I*e.omega*e.omega-initialEnergy+e.clutchWheelJ+e.clutchHeatJ-e.gasJ+e.frictionJ;
  check(std::abs(residual)<1e-5,"cumulative engine energy identity",i);
  check(e.drive[0]==e.drive[1]&&e.drive[2]==0&&e.drive[3]==0,"equal open-diff front torque",i);
  check(e.theta>=prevPhase&&e.omega>=0&&e.rpm()<6600,"monotone finite crank",i);prevPhase=e.theta;
  double loadTotal=0;for(int j=0;j<4;j++){check(v.loads[j]>0&&std::isfinite(v.omega[j])&&std::isfinite(v.spin[j]),"source contact/wheel rotation",i);minN=std::min(minN,v.loads[j]);maxN=std::max(maxN,v.loads[j]);maxSlip=std::max(maxSlip,std::abs(v.slip[j]));loadTotal+=v.loads[j];}
  maxLongLoad=std::max(maxLongLoad,std::abs(v.loads[0]+v.loads[1]-v.loads[2]-v.loads[3]));
  maxLatLoad=std::max(maxLatLoad,std::abs(v.loads[0]+v.loads[2]-v.loads[1]-v.loads[3]));
  check(v.off==0&&v.barrier==0&&v.invalid==0&&v.rejected==0,"no course containment",i);
  check(std::abs(e.clutchWheelJ-prevEnergy)<1e5,"no torque discontinuity above bounded impulse",i);prevEnergy=e.clutchWheelJ;
  maxR=std::max(maxR,std::abs(residual));maxCrank=std::max(maxCrank,e.rpm());minCrank=std::min(minCrank,e.rpm());maxW=std::max(maxW,std::abs(e.drive[0]));drive+=e.drive[0]>0;brake+=input.brake>0.;negative+=e.drive[0]<0.;splitTicks+=split;
  if(i%24==0)std::cout<<i<<','<<v.U<<','<<v.W<<','<<v.yaw<<','<<v.state.q[1]<<','<<v.state.q[2]<<','<<v.loads[0]<<','<<v.loads[1]<<','<<v.loads[2]<<','<<v.loads[3]<<','<<e.rpm()<<','<<e.theta<<','<<e.drive[0]<<','<<e.drive[1]<<','<<e.gasJ<<','<<e.frictionJ<<','<<e.clutchHeatJ<<','<<e.clutchWheelJ<<','<<e.lastResidual<<','<<v.iceWheelResidual<<','<<v.singleForceResidual<<','<<v.maxEllipseExcess<<','<<input.throttle<<','<<input.brake<<','<<e.events<<'\n';
  if(!split&&v.laps>=2)break;
 }
 if(wav)fclose(wav);
 check(split||v.laps>=2,"two clean laps",i);
 check(maxCrank<6600&&minCrank>=740.,"low-speed crank reserve",i);
 check(v.assist.maxHighSpeedSlip<=.160001,"bounded rolling slip",i);
 std::cerr<<"DIAGNOSTIC maxSlip="<<maxSlip<<" rolling="<<v.assist.maxHighSpeedSlip<<" prediction="<<v.assist.maxPredictionError<<" finalSpeed="<<v.speed()<<"\n";
 check(maxSlip<.45&&v.assist.maxPredictionError<1e-9,"all-phase slip/contact prediction",i);
 check(v.assist.tcTicks>0&&v.assist.brakeHeat>=0,"active TC and passive brakes",i);
 if(split)check(v.assist.absTicks>0&&v.speed()<.04,"active ABS with parked recovery",i);
 check(drive>0&&brake>0&&v.ice.events>0&&maxLongLoad>100&&maxLatLoad>100,"observable physical variation",i);
 std::cerr<<std::setprecision(12)<<"PASS "<<(split?"split":"mapped")<<" checks="<<checks<<" ticks="<<v.ticks<<" laps="<<v.laps<<" best="<<v.best<<" speed="<<v.maxV<<" accel="<<v.maxA<<" pitch="<<v.maxPitch<<" roll="<<v.maxRoll<<" loadMin="<<minN<<" loadMax="<<maxN<<" loadLongSpan="<<maxLongLoad<<" loadLateralSpan="<<maxLatLoad<<" maxSlip="<<maxSlip<<" rpmMin="<<minCrank<<" rpmMax="<<maxCrank<<" maxWheelTorque="<<maxW<<" driveTicks="<<drive<<" brakeTicks="<<brake<<" negativeTorqueTicks="<<negative<<" events="<<v.ice.events<<" gasJ="<<v.ice.gasJ<<" frictionJ="<<v.ice.frictionJ<<" clutchHeatJ="<<v.ice.clutchHeatJ<<" clutchWheelJ="<<v.ice.clutchWheelJ<<" residualJ="<<maxR<<" wheelResidualJ="<<v.iceWheelResidual<<" forceResidualNs="<<v.singleForceResidual<<" ellipseResidualN="<<v.maxEllipseExcess<<" tcTicks="<<v.assist.tcTicks<<" absTicks="<<v.assist.absTicks<<" stallTicks="<<v.assist.stallTicks<<" maxHighSpeedSlip="<<v.assist.maxHighSpeedSlip<<" predictError="<<v.assist.maxPredictionError<<" brakeHeat="<<v.assist.brakeHeat<<" audioPeak="<<peak<<" finalSpeed="<<v.speed()<<"\n";
}

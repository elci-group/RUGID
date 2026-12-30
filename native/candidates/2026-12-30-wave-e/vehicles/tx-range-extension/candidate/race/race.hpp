#pragma once
#include <cmath>
#include <array>
#include <vector>
#include <fstream>
#include <limits>
#include <cassert>
#include <type_traits>
#include <utility>
#include <cstring>
#include "../terra.hpp"
namespace race {
using namespace terra_boing;
constexpr double step=1./240.,g=9.80665,wheelR=.315,cg=.100,wb=2.50,track=1.54;
struct Near {double s=0,d=0;V p{},t{};};
struct Course {
 std::vector<V> p;std::vector<double>s;double length=0;
 bool load(const char* path){std::ifstream f(path);float x,z;while(f>>x>>z)p.push_back({x,0,z});if(p.size()<8)return false;
 for(size_t i=0;i<p.size();i++){s.push_back(length);length+=(p[(i+1)%p.size()]-p[i]).span();}return length>20;}
 V at(double d)const{d=fmod(d+length,length);if(d<0)d+=length;auto i=std::upper_bound(s.begin(),s.end(),d)-s.begin();size_t k=i?i-1:p.size()-1;V a=p[k],b=p[(k+1)%p.size()];return a+(b-a)*float((d-s[k])/(k+1<p.size()?s[k+1]-s[k]:length-s[k]));}
 Near nearest(V q)const{Near r;r.d=1e9;for(size_t i=0;i<p.size();i++){V a=p[i],d=p[(i+1)%p.size()]-a;q.y=0;float t=clamp((q-a).dot(d)/d.dot(d));V b=a+d*t;float dd=(q-b).span();if(dd<r.d)r={s[i]+t*d.span(),dd,b,d.normal()};}return r;}
};
struct InputCmd {double steer=0,throttle=0,brake=0;int direction=1;};
 // Optional physical per-contact grip scale, only consulted by opt-in Pilot05.
 // Existing ground API and material-role semantics remain byte exact.
 template<class T,class=void>struct GroundGrip{static double get(const T&){return 1.;}};
 template<class T>struct GroundGrip<T,std::void_t<decltype(std::declval<T>().gripScale)>>{static double get(const T& t){return double(t.gripScale);}};
#include "bus-torque.hpp"
#include "tx-range-extender.hpp"
#include "ice-native.hpp"
#include "ice-control.hpp"
#include "mini-manual-spec.hpp"
#include "ice-transmission.hpp"
struct Vehicle {
 TxRangeExtender rex{};
 terra_boing::Setup cfg{};State state{};Input last{};Output bo{};
 bool txCandidate=false; unsigned txTcTicks=0,txAbsTicks=0; double txHighSpeedSlip=0.,txPredictError=0.;
 bool terraDriver75=false;terra::Loaded terraLoaded{};
 bool candidateBus=false,candidateIce=false,controlledIce=false,multiIce=false;BusTorque bus{}; Ice ice{}; IceAssist assist{}; IceTransmission transmission{}; double iceWheelResidual=0; double singleForceResidual=0,maxEllipseExcess=0;
 double X=0,Z=0,Y0=0,U=0,W=0,yaw=0,yawRate=0,steer=0,omega[4]{},spin[4]{},loads[4]{},slip[4]{},fxs[4]{},fys[4]{},steerW[4]{};
 double mass=0,Iz=0,clock=0,lastS=0,progress=0,lapStart=0,best=0,energy=0,maxV=0,maxA=0,maxRoll=0,maxPitch=0,maxDist=0,minLoad=1e9,maxLoad=0;
 double lastAx=0,lastAy=0,baseOffset=0;int ticks=0,laps=0,gate=0,off=0,barrier=0,rejected=0,invalid=0;bool lapClean=true;
 void setup(const Course&c,double h){boing_preset(SPORT,&cfg);cfg.mass=1020;cfg.front=wb*.46;cfg.rear=wb*.54;cfg.track[0]=cfg.track[1]=track;cfg.height=.48;
  cfg.pitch_inertia=cfg.mass*.21*wb*wb;cfg.roll_inertia=cfg.mass*.18*track*track;
  mass=cfg.mass;for(int i=0;i<4;i++){cfg.wheel[i].mass=34;mass+=34;last.health[i]=1;}
  Iz=mass*(4.05*4.05+1.82*1.82)/12.*.83;
  X=c.p[0].x;Z=c.p[0].z;V d=(c.at(2)-c.p[0]).normal();yaw=atan2(d.z,d.x);Y0=h;lastS=c.nearest(pos()).s;
 }
 // Opt-in only, never selected by the existing title or browser UI.
 bool configureGenericBus(double soc,bool controlled=false){if(ticks||candidateIce||!std::isfinite(soc)||soc<0||soc>1)return false;candidateBus=true;if(!boing_preset(BUS,&cfg))return false;
  // Earlier generic bus total mass includes the four unsprung corners;
  // rotor reflected inertia is in wheel integration, not added to chassis mass.
  mass=13500.;double unsprung=0;for(int i=0;i<4;i++)unsprung+=cfg.wheel[i].mass;double scale=(mass-unsprung)/cfg.mass;cfg.mass=mass-unsprung;cfg.pitch_inertia*=scale;cfg.roll_inertia*=scale;
  Iz=mass*(10.5*10.5+2.5*2.5)/12.*.83;bus.stored=bus.initialStored=soc*bus.capacity;bus.controlled=controlled;return true;}
 // Source-geometry 2017 TX Vista comparator; actual donor is authored art, not OEM CAD.
 // Both source pin and trim selection must be explicitly provided. EV-only scenario.
 bool configureTaxiTX2017(const char* verifiedMasterSha,double soc,bool loaded=true){
  if(!verifiedMasterSha||std::strcmp(verifiedMasterSha,"8c800fc40fa3941c5d417f6608475e11da2947ce6451a0e61030e11790a62348")||ticks||candidateBus||candidateIce||!std::isfinite(soc)||soc<0||soc>1)return false;
  Vehicle pending=*this;
  if(!boing_preset(COMFORT,&pending.cfg))return false;
  auto &c=pending.cfg;c.mass=2230.-4.*40.;c.front=1.493;c.rear=1.493;c.track[0]=1.620;c.track[1]=1.625;c.height=.65;
  c.pitch_inertia=c.mass*.21*2.986*2.986;c.roll_inertia=c.mass*.18*1.6225*1.6225;
  // Spring/damper targets are engineering priors; not measured OEM coefficients.
  for(int i=0;i<4;i++){
   auto &w=c.wheel[i];w.mass=40.;double wk=terra::wheelRate(c.mass*.25,i<2?1.25:1.35),dc=terra::damping(c.mass*.25,wk,.32);
   w.spring={.10,wk*.05,wk*.10,wk*.20};w.compression={.25,dc*.125,dc*.25,dc*.50};w.rebound=w.compression;
  }
  pending.mass=2230.;pending.Iz=pending.mass*(4.857*4.857+1.874*1.874)/12.*.83;
  if(loaded){
   // CG origin at axle midpoint x=-.0055. Actual archive seat top=(.49,.654,.413); +.25m assumed seated CoM.
   pending.terraLoaded=terra::load(c,{75.,.4955,-.413,.904});pending.terraDriver75=true;c=pending.terraLoaded.setup;pending.mass=pending.terraLoaded.totalKg;
   pending.Iz+=2230.*75./pending.mass*(.4955*.4955+.413*.413);
   const auto f=pending.heading(),r=f.side();pending.X+=f.x*pending.terraLoaded.longitudinalCG_shift-r.x*pending.terraLoaded.lateralCG;pending.Z+=f.z*pending.terraLoaded.longitudinalCG_shift-r.z*pending.terraLoaded.lateralCG;
  }else{
   // Same FL/FR native orientation for the comparison; zero occupant is exact unladen mass.
   pending.terraLoaded=terra::load(c,{0.,0.,0.,.65});pending.terraDriver75=true;c=pending.terraLoaded.setup;
  }
  pending.txCandidate=pending.candidateBus=true;auto &b=pending.bus;b.controlled=true;b.capacity=24.2*3600000.;b.stored=b.initialStored=soc*b.capacity;
  b.ratio=9.5;b.gear=.96;b.motor=.93;b.maxDriveMotorNm=255.;b.maxDriveW=110000./b.motor;b.maxMotorRPM=11500.;b.maxRegenMotorNm=140.;b.maxChargeW=45000.;b.rad=.345;b.wheelJ=1.50;b.rotorJ=.055;b.brakeForceN=2305.*9.80665*.95;b.diffLimitNm=0.;b.transferBudgetNm=0.;
  if(!b.validate())return false;*this=pending;return true;
 }
 bool configureTaxiTX2017Rex(const char* verifiedMasterSha,double soc,double fuelL=32.4,bool loaded=true){
  Vehicle pending=*this;
  if(!pending.configureTaxiTX2017(verifiedMasterSha,soc,loaded)||!pending.rex.configure(fuelL))return false;
  *this=pending;return true;
 }
 bool configureGenericIce(bool assistEnabled=false){if(ticks||candidateBus||transmission.miniManual)return false;candidateIce=true;controlledIce=assistEnabled;multiIce=false;transmission.miniManual=false;return true;}
 bool configureTransmission(){if(!configureGenericIce(true))return false;multiIce=true;transmission.miniManual=false;return true;}
 bool configureMiniManual(const char* verifiedMeshSha){
  // Caller must have checked actual donor bytes against the pinned digest.
  if(!verifiedMeshSha||std::strcmp(verifiedMeshSha,MiniManualSpec::meshSha256)||ticks||candidateBus||candidateIce)return false;
  if(!configureTransmission())return false;
  transmission.miniManual=true;transmission.usedRatio=MiniManualSpec::ratio(1);
  cfg.mass=MiniManualSpec::curbMass-4.*34.;mass=MiniManualSpec::curbMass;
  // CG split, wheel mass, inertias and springs remain explicit Stage05 estimates.
  cfg.front=MiniManualSpec::wheelbase*.46;cfg.rear=MiniManualSpec::wheelbase*.54;
  cfg.track[0]=cfg.track[1]=MiniManualSpec::track;
  cfg.pitch_inertia=cfg.mass*.21*MiniManualSpec::wheelbase*MiniManualSpec::wheelbase;
  cfg.roll_inertia=cfg.mass*.18*MiniManualSpec::track*MiniManualSpec::track;
  Iz=mass*(3.773520*3.773520+1.811427*1.811427)/12.*.83;
  return true;
 }
 bool configureMiniDriver75(const char* verifiedMeshSha){
  if(!configureMiniManual(verifiedMeshSha))return false;
  terraLoaded=terra::load(cfg,{75.,.1795-.0998,-.3805,.7215});
  terraDriver75=true;cfg=terraLoaded.setup;mass=terraLoaded.totalKg;
  const double reduced=MiniManualSpec::curbMass*75./mass;
  Iz+=reduced*(std::pow(.1795-.0998,2)+std::pow(.3805,2));
  // Native forward X/right Z. Terra/Boing physical side positive-left.
  const auto f=heading(),right=f.side();
  X+=f.x*terraLoaded.longitudinalCG_shift-right.x*terraLoaded.lateralCG;
  Z+=f.z*terraLoaded.longitudinalCG_shift-right.z*terraLoaded.lateralCG;
  return true;
 }
 double wheelSide(int i)const{
   const double old=(i%2?-.5:.5)*axleTrack(i);
   return terraDriver75?(-old+terraLoaded.lateralCG):old;
 }
 bool suspension(const Input* a,const Input* b){
  return terraDriver75?boing_step_loaded(&terraLoaded,&state,a,b,step,&bo):boing_step(&cfg,&state,a,b,step,&bo);
 }
 double wheelRadius()const{return transmission.miniManual?MiniManualSpec::radius:wheelR;}
 bool requestGear(int requested){if(!multiIce||requested< -1||requested>6)return false;if(requested>0&&IceTransmission::rpm(std::max(0.,(omega[0]+omega[1])*.5)*transmission.ratioFor(requested))>6100.)return false;return transmission.requestGear(requested);}
 double wheelbase()const{return candidateBus||transmission.miniManual?cfg.front+cfg.rear:wb;}
 double axleTrack(int i)const{return candidateBus||transmission.miniManual?cfg.track[i/2]:track;}
 template<class Ground>bool initialise(Ground ground){
  double road[4];for(int i=0;i<4;i++){auto at=ground(hub(i));if(!at.valid||at.role!=31)return false;road[i]=at.h-Y0;last.road[i]=road[i];state.q[3+i]=road[i];}
  state.q[1]=((road[0]+road[1])-(road[2]+road[3]))/(2*wheelbase());
  state.q[2]=((road[0]+road[2])-(road[1]+road[3]))/(2*axleTrack(0));
  state.q[0]=(road[0]+road[1]+road[2]+road[3])/4.+cg*state.q[1];
  for(int i=0;i<240;i++)if(!suspension(&last,&last))return false;
  return true;
 }
 V pos()const{return{float(X),0,float(Z)};}
 V heading()const{return dir(float(yaw));}
 V hub(int i)const{double a=i<2?cfg.front:-cfg.rear;double s=wheelSide(i);return pos()+heading()*float(a)+heading().side()*float(s);}
 double speed()const{return hypot(U,W);}
 template<class Ground>bool advance(const InputCmd&cmd,const Course&c,Ground ground){
   // The DC offer is transient internal authority: never accept externally
   // staged source joules in an existing vehicle or in a subsequent tick.
   if(bus.sourceOfferJ!=0.)return false;
   if(candidateIce){
     if(!std::isfinite(cmd.steer)||!std::isfinite(cmd.throttle)||!std::isfinite(cmd.brake)||cmd.direction!=1)return false;
     Vehicle pending=*this;if(!pending.advanceImpl(cmd,c,ground))return false;*this=pending;return true;
   }
   if(!candidateBus)return advanceImpl(cmd,c,ground);
   if(!std::isfinite(cmd.steer+cmd.throttle+cmd.brake)||!bus.validate())return false;
   // Candidate opt-in transaction: a late invalid surface, plant or physical
   // state cannot publish a partially updated suspension/wheel/battery.
   Vehicle pending=*this;
   if(bus.controlled){
      if(cmd.direction<-1||cmd.direction>1)return false;
      if(cmd.direction!=bus.direction){
        if(speed()>.12||std::max({std::abs(omega[0]),std::abs(omega[1]),std::abs(omega[2]),std::abs(omega[3])})>.25)return false;
        pending.bus.direction=cmd.direction;
      }
   }
   if(pending.rex.enabled){
      if(!pending.txCandidate||!pending.bus.controlled||
         !pending.rex.prepare(step,pending.bus.stored,pending.bus.capacity))return false;
      pending.bus.sourceOfferJ=pending.rex.offeredJ;
   }
   if(!pending.advanceImpl(cmd,c,ground))return false;
   if(pending.rex.enabled){
      if(!pending.rex.accept(step,pending.bus.sourceDirectJ,pending.bus.sourcePackJ,pending.bus.returnedRegenJ))return false;
      pending.bus.sourceOfferJ=0.;
   }
   *this=pending;return true;
 }
 private:
 template<class Ground>bool advanceImpl(const InputCmd&cmd,const Course&c,Ground ground){
   V f=heading(),l=f.side();double target=clamp(float(cmd.steer),-1,1)*(txCandidate?.75:.49);
   steer+=std::clamp(target-steer,-1.6*step,1.6*step);
   Input in{};in.ax=lastAx;in.ay=terraDriver75?-lastAy:lastAy;
   int roles[4]{};double gripScale[4]{1.,1.,1.,1.};
   for(int i=0;i<4;i++){in.health[i]=1;auto q=ground(hub(i));if(!q.valid)return false;in.road[i]=q.h-Y0;roles[i]=q.role;
     if(candidateIce||(candidateBus&&bus.controlled)){gripScale[i]=GroundGrip<decltype(q)>::get(q);if(!std::isfinite(gripScale[i])||gripScale[i]<0.||gripScale[i]>1.25)return false;}
   }
   if(!suspension(&last,&in)){rejected++;return false;}last=in;
   const double speed0=speed(),air=txCandidate?.5*1.225*.98*speed0*speed0:candidateBus?5.5*speed0*speed0:.5*1.225*(transmission.miniManual?MiniManualSpec::CdA:.69)*speed0*speed0;
   if(candidateBus&&bus.controlled){
     double longitudinal[4]{},limitTorque[4]{};
     for(int i=0;i<4;i++){
       const double ax=i<2?cfg.front:-cfg.rear,side=wheelSide(i);
       double d=0.;if(i<2&&fabs(steer)>1e-7){const double R=wheelbase()/tan(steer);d=atan(wheelbase()/(R-side));}
       const double u=U-yawRate*side,v=W+yawRate*ax,cs=cos(d),sn=sin(d),a=cs*u+sn*v,b=-sn*u+cs*v;
       const double traction=(roles[i]==31?.92:roles[i]==26?.74:.45)*gripScale[i];
       const double cap=std::max(0.,bo.normal[i])*traction,Cy=9000./(1.+fabs(a)*.20)*(mass/1156.);
       const double lateral=std::min(cap,std::abs(Cy*b));
       longitudinal[i]=a;limitTorque[i]=sqrt(std::max(0.,cap*cap-lateral*lateral))*bus.rad;
     }
     bus.requestControlled(cmd.throttle,cmd.brake,omega,longitudinal,limitTorque,gripScale,U,step);
   } else if(candidateBus)bus.request(cmd.throttle,cmd.brake,omega,step);
   // TX-only open-differential predictor: one actuator request, no secondary tyre force.
   double txPredicted[4]{};
   if(txCandidate){
     struct Contact {double a,b,cap,cx,cy,w,I;};
     Contact t[4];
     for(int i=0;i<4;i++){
      const double ax=i<2?cfg.front:-cfg.rear,side=wheelSide(i);double d=0.;
      if(i<2&&fabs(steer)>1e-7){double R=wheelbase()/tan(steer);d=atan(wheelbase()/(R-side));}
      const double u=U-yawRate*side,v=W+yawRate*ax,cs=cos(d),sn=sin(d),a=cs*u+sn*v,b=-sn*u+cs*v;
      const double traction=(roles[i]==31?.92:roles[i]==26?.74:.45)*gripScale[i];
      t[i]={a,b,std::max(0.,bo.normal[i])*traction,7800./(1.+fabs(a)*.12)*mass/1156.,9000./(1.+fabs(a)*.20)*mass/1156.,omega[i],bus.inertia(i)};
     }
     auto predict=[&](int i,double drive,double brake){auto q=t[i];const double r=bus.rad;double ds=q.w+step*drive/q.I;
      double fs=ds-std::clamp(ds,-brake*step/q.I,brake*step/q.I);
      double tx=q.cx*(r*fs-q.a)/(1+q.cx*r*r*step/q.I),ty=-q.cy*q.b,mag=hypot(tx,ty);if(mag>q.cap&&mag>0)tx*=q.cap/mag;
      return fs-step*r*tx/q.I;};
     auto allow=[&](int i,double demand,bool braking){auto q=t[i];if(demand<=0.)return 0.;if(braking&&fabs(q.a)<.20)return demand;
       double sign=braking&&q.a<0.?-1.:braking?1.:bus.direction,limit=.16*std::max(.5,fabs(q.a));
       auto okay=[&](double a){double s=sign*(bus.rad*predict(i,braking?0.:sign*a,braking?a:0.)-q.a);return braking?s>=-limit:s<=limit;};
       if(okay(demand))return demand;if(!okay(0.))return 0.;double lo=0.,hi=demand;for(int j=0;j<28;j++){double x=(lo+hi)*.5;if(okay(x))lo=x;else hi=x;}return lo;};
     double request=fabs(bus.drive[2]);double cap=std::min(allow(2,request,false),allow(3,request,false));txTcTicks+=cap+1e-7<request;
     bus.drive[2]=bus.drive[3]=bus.direction*cap;
     bool abs=false;
     for(int i=0;i<4;i++){double b=bus.regen[i]+bus.fric[i],newb=allow(i,b,true);abs|=newb+1e-7<b;
      if(b>0){bus.regen[i]*=newb/b;bus.fric[i]*=newb/b;}txPredicted[i]=predict(i,bus.drive[i],bus.regen[i]+bus.fric[i]);}
     txAbsTicks+=abs;
   }
   if(candidateIce){
     if(controlledIce){
       for(int i=0;i<4;i++){
         const double ax=i<2?cfg.front:-cfg.rear,side=wheelSide(i);
         double d=0.;if(i<2&&fabs(steer)>1e-7){const double R=wheelbase()/tan(steer);d=atan(wheelbase()/(R-side));}
         const double u=U-yawRate*side,v=W+yawRate*ax,cs=cos(d),sn=sin(d),a=cs*u+sn*v,b=-sn*u+cs*v;
         const double cap=std::max(0.,bo.normal[i])*(roles[i]==31?.92:roles[i]==26?.74:.45)*gripScale[i];
         assist.contacts[i]={a,b,cap,7800./(1.+fabs(a)*.12),9000./(1.+fabs(a)*.20),omega[i],wheelRadius(),transmission.miniManual?.20:.65};
       }
       assist.predict(cmd.throttle,cmd.brake,step);
       if(multiIce){if(!transmission.step(ice,cmd.throttle,cmd.brake,omega,step,assist.driveCap,assist.dragCap))return false;}
       else if(!ice.request(cmd.throttle,cmd.brake,omega,step,true,assist.driveCap,assist.dragCap))return false;
       assist.requestBrake(cmd.brake,ice.drive,step);
       if(ice.rpm()<760.)assist.stallTicks++;
     }else if(!ice.request(cmd.throttle,cmd.brake,omega,step))return false;
   }
   double initialU=U,initialW=W,initialYawRate=yawRate;
   double totalX=0,totalY=0,mom=0;double nf=0;
   // Wheel rotation and signed per-contact velocities. Implicit longitudinal tyre compliance, then shared friction ellipse.
   for(int i=0;i<4;i++){
     double ax=i<2?cfg.front:-cfg.rear,side=wheelSide(i);
     double d=0;if(i<2&&fabs(steer)>1e-7){double R=wheelbase()/tan(steer);d=atan(wheelbase()/(R-side));}
     steerW[i]=d;
     double u=U-yawRate*side,v=W+yawRate*ax;
     double cs=cos(d),sn=sin(d),a=cs*u+sn*v,b=-sn*u+cs*v;
     double normal=std::max(0.,bo.normal[i]);loads[i]=normal;nf+=normal;if(normal<minLoad)minLoad=normal;maxLoad=std::max(maxLoad,normal);
     double traction=roles[i]==31?.92:roles[i]==26?.74:.45;
     if(candidateIce||(candidateBus&&bus.controlled))traction*=gripScale[i];
     double cap=normal*traction, Cx=7800./(1.+fabs(a)*.12),Cy=9000./(1.+fabs(a)*.20);
     if(candidateBus){Cx*=mass/1156.;Cy*=mass/1156.;}
     double torque=candidateIce?ice.drive[i]:candidateBus?bus.drive[i]:(i<2?std::clamp(cmd.throttle,0.,1.)*370:0.);
     // brake applied through actual wheel torque, preserving momentum and static hold
     double brake=candidateBus?bus.regen[i]+bus.fric[i]:controlledIce?assist.brake[i]:std::clamp(cmd.brake,0.,1.)*(i<2?700:420);
     double I=candidateBus?bus.inertia(i):1.05, r=candidateBus?bus.rad:wheelRadius();
     double oldOmega=omega[i],drive=omega[i]+step*torque/I;
     double coupled=candidateBus&&bus.controlled?drive+step*bus.diff[i]/I:drive;
     double br=std::clamp(coupled,-brake*step/I,brake*step/I);
     double free=coupled-br;double tx=Cx*(r*free-a)/(1+Cx*r*r*step/I),ty=-Cy*b;
     double mag=hypot(tx,ty);if(mag>cap&&mag>0){tx*=cap/mag;ty*=cap/mag;}
     omega[i]=free-step*r*tx/I;spin[i]+=omega[i]*step;
     if(candidateBus){if(bus.controlled)bus.accountControlled(i,oldOmega,drive,coupled,free,omega[i],step);else bus.account(i,oldOmega,drive,free,omega[i],step);maxEllipseExcess=std::max(maxEllipseExcess,hypot(tx,ty)-cap);}
     if(candidateIce){ const double work=(drive-oldOmega)*I*(drive+oldOmega)*.5+(free-drive)*I*(free+drive)*.5+(omega[i]-free)*I*(omega[i]+free)*.5; iceWheelResidual=std::max(iceWheelResidual,std::abs(.5*I*(omega[i]*omega[i]-oldOmega*oldOmega)-work));maxEllipseExcess=std::max(maxEllipseExcess,hypot(tx,ty)-cap);}
     if(!candidateBus&&!candidateIce&&cmd.brake>.8&&fabs(a)<.04&&fabs(omega[i])<.2)omega[i]=0;
     slip[i]=(r*omega[i]-a)/std::max(.5,fabs(a));fxs[i]=tx;fys[i]=ty;
     if(txCandidate){txPredictError=std::max(txPredictError,std::abs(omega[i]-txPredicted[i]));if(fabs(a)>=.65)txHighSpeedSlip=std::max(txHighSpeedSlip,fabs(slip[i]));if(txPredictError>1e-9)return false;}
     if(controlledIce){
       const double error=std::abs(omega[i]-assist.contacts[i].finalOmega(torque,brake,step));
       assist.maxPredictionError=std::max(assist.maxPredictionError,error);
       assist.brakeHeat+=(drive-free)*I*(drive+free)*.5;
       assist.maxPredictedSlip=std::max(assist.maxPredictedSlip,std::abs(slip[i]));
       if(std::abs(a)>=.65)assist.maxHighSpeedSlip=std::max(assist.maxHighSpeedSlip,std::abs(slip[i]));
       if(error>1e-9||assist.brakeHeat<0.||!(std::isfinite(assist.brakeHeat)))return false;
     }
     double rolling=normal*(txCandidate?.012:candidateBus?.009:.013)*tanh(a/.35);
     double fx=cs*(tx-rolling)-sn*ty,fy=sn*(tx-rolling)+cs*ty;
     totalX+=fx;totalY+=fy;mom+=ax*fy-side*fx;energy+=std::max(0.,torque*omega[i])*step;
   }
   if(candidateBus&&!(bus.controlled?bus.settleControlled(step):bus.settle(step)))return false;
   if(speed0>1e-6){totalX-=air*U/speed0;totalY-=air*W/speed0;}
   // Terrain-gradient gravity. The same sampled terrain provides wheel heights.
   double slopeX=((in.road[0]+in.road[1])-(in.road[2]+in.road[3]))/(2*wheelbase());
   double slopeY=((in.road[0]+in.road[2])-(in.road[1]+in.road[3]))/(2*axleTrack(0));
   totalX-=mass*g*slopeX;totalY-=mass*g*(terraDriver75?-slopeY:slopeY);
   Near n=c.nearest(pos());maxDist=std::max(maxDist,n.d);
   bool anyOff=false;for(int role:roles)if(role!=31)anyOff=true;
   if(anyOff){off++;lapClean=false;}
   // Fictional closed handling-course containment: one dissipative virtual wall,
   // force only; never rewrites pose or velocity. Can invalidate a lap.
   if(n.d>1.20){V outward=(pos()-n.p).normal();V vel=f*float(U)+l*float(W);double out=vel.dot(outward);
     double F=std::clamp(24000*(n.d-1.20)+3400*std::max(0.,out),0.,42000.);
     totalX-=F*outward.dot(f);totalY-=F*outward.dot(l);barrier++;lapClean=false;}
   lastAx=std::clamp(totalX/mass,-20.,20.);lastAy=std::clamp(totalY/mass,-20.,20.);
   double priorYaw=yaw;
   // integrate momentum in rotating body frame; yaw determined only by tire moments.
   U+=step*(totalX/mass+yawRate*W); W+=step*(totalY/mass-yawRate*U);
   if(candidateBus||candidateIce){singleForceResidual=std::max({singleForceResidual,std::abs((U-initialU)*mass-step*(totalX+mass*initialYawRate*initialW)),std::abs((W-initialW)*mass-step*(totalY-mass*initialYawRate*U))});}
   yawRate+=step*(mom/Iz);yaw+=step*yawRate;
   V forward=dir(float((yaw+priorYaw)*.5));X+=step*(forward.x*U+forward.side().x*W);Z+=step*(forward.z*U+forward.side().z*W);
   clock+=step;ticks++;maxV=std::max(maxV,speed());maxA=std::max(maxA,hypot(lastAx,lastAy));maxRoll=std::max(maxRoll,fabs(state.q[2]));maxPitch=std::max(maxPitch,fabs(state.q[1]));
   if(!std::isfinite(X+Z+U+W+yaw)||speed()>80||n.d>6)return false;
   Near k=c.nearest(pos());double ds=k.s-lastS;if(ds>c.length*.5)ds-=c.length;if(ds<-c.length*.5)ds+=c.length;lastS=k.s;
   if(fabs(ds)<1.5&&k.d<1.6){progress+=ds;while(gate<3&&progress>=(gate+1)*c.length/4)gate++;
    if(progress>=c.length&&gate==3){double lap=clock-lapStart;if(lapClean){laps++;if(best==0||lap<best)best=lap;}else invalid++;lapStart=clock;progress-=c.length;gate=0;lapClean=true;}
   }
   return true;
 }
 public:
 InputCmd autopilot(const Course&c)const{
   auto n=c.nearest(pos());double look=std::clamp(1.9+speed()*.2,1.9,3.7);V q=c.at(n.s+look)-pos();double angle=wrap(atan2(q.z,q.x)-yaw);
   double turning=wrap(atan2((c.at(n.s+5)-c.at(n.s+3)).z,(c.at(n.s+5)-c.at(n.s+3)).x)-atan2(n.t.z,n.t.x));
   double want=std::clamp(6.3-6.8*fabs(turning),3.15,6.3);
   double desired=atan2(2*((transmission.miniManual||txCandidate)?wheelbase():wb)*sin(angle),std::max(.5,double(q.span())));
   double err=want-U;
   return {std::clamp(desired/(txCandidate?.75:.49),-1.,1.),std::clamp(err*.32,0.,1.),std::clamp(-err*.45,0.,1.)};
 }
};
}

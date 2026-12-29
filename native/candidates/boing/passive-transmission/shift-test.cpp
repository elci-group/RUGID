#include <cassert>
#include "render.hpp"
#include "race.hpp"
#include <iostream>
#include <iomanip>
#include <cstring>
#include <random>
using namespace race;
struct Ground{double h;int role;bool valid;double gripScale=1.;};
static unsigned checks=0;
void ck(bool b,const char*label,int tick){++checks;if(!b){std::cerr<<"FAIL "<<label<<" tick="<<tick<<" check="<<checks<<"\n";abort();}}
Course course(){Course c;c.p={{0,0,0},{1000,0,0},{2000,0,0},{3000,0,0},{3000,0,300},{2000,0,300},{1000,0,300},{0,0,300},{0,0,150}};for(size_t i=0;i<c.p.size();i++){c.s.push_back(c.length);c.length+=(c.p[(i+1)%c.p.size()]-c.p[i]).span();}return c;}
static auto flat=[](V){return Ground{0.,31,true,1.};};
void init(Vehicle&v,const Course&c,double speed,int gear){
 v.setup(c,0);ck(v.configureTransmission()&&v.initialise(flat),"setup",0);
 v.U=speed;for(double&w:v.omega)w=speed/wheelR;
 v.transmission.gear=v.transmission.target=gear;v.transmission.usedRatio=IceTransmission::ratios[gear];
 v.ice.omega=std::max(900.*Ice::pi/30.,IceTransmission::ratios[gear]*speed/wheelR);
}
struct Stats{double e0=0,maxResidual=0,peakV=0,peakRpm=0,peakSlip=0,minRpm=1e9,peakDeltaV=0,peakDeltaOmega=0;
 unsigned zero=0,swaps=0,active=0,gearMask=0;};
void observe(const Vehicle&before,const Vehicle&v,Stats&st,int tick){
 const auto&t=v.transmission;const auto&i=v.ice;
 ck(i.ticks==before.ice.ticks+1&&v.ticks==before.ticks+1,"single authority",tick);
 ck(t.gear>=0&&t.gear<=6&&t.clutch>=0&&t.clutch<=1,"selector finite",tick);
 ck(i.drive[0]==i.drive[1]&&i.drive[2]==0&&i.drive[3]==0,"equal open diff",tick);
 ck(i.drive[0]<=v.assist.driveCap+1e-8&&i.drive[0]>=-v.assist.dragCap-1e-8,"actual tyre torque cap",tick);
 ck(std::abs(t.lastImpulse*t.usedRatio*.5/step-i.drive[0])<1e-8,"crank-wheel impulse",tick);
 const double actualWheel=.5*Ice::wheelI*(std::pow(before.omega[0]+i.drive[0]*step/Ice::wheelI,2)+std::pow(before.omega[1]+i.drive[1]*step/Ice::wheelI,2)-std::pow(before.omega[0],2)-std::pow(before.omega[1],2));
 ck(std::abs(actualWheel-t.lastWheelWork)<1e-8,"actual pre-tyre work",tick);
 ck(t.lastHeat>=0&&std::abs(t.lastEngineWork+t.lastWheelWork+t.lastHeat)<1e-8,"passive clutch energy",tick);
 const double residual=.5*Ice::I*i.omega*i.omega-st.e0+i.clutchWheelJ+i.clutchHeatJ-i.gasJ+i.frictionJ;
 ck(std::abs(residual)<1e-4,"total crank energy identity",tick);
 ck(v.singleForceResidual<1e-6&&v.iceWheelResidual<1e-8&&v.maxEllipseExcess<1e-8&&v.assist.maxPredictionError<1e-9,"existing single force/tyre prediction",tick);
 ck(i.rpm()<6600&&i.rpm()>=740&&i.theta>=before.ice.theta,"crank bounded naturally",tick);
 ck(!v.off&&!v.barrier&&!v.rejected&&!v.invalid,"no containment or failure",tick);
 for(int j=0;j<4;j++)ck(v.loads[j]>0,"physical contact loads",tick);
 if(t.clutch==0){ck(i.drive[0]==0.&&t.lastHeat==0.&&t.lastWheelWork==0.&&t.lastEngineWork==0.,"true disconnected",tick);st.zero++;}
 if(t.gear!=before.transmission.gear){ck(t.clutch==0&&before.transmission.clutch==0&&i.drive[0]==0,"swap in disengaged dwell",tick);st.swaps++;}
 st.active+=t.clutch>0&&t.clutch<1;st.gearMask|=1u<<t.gear;
 st.maxResidual=std::max(st.maxResidual,std::abs(residual));st.peakV=std::max(st.peakV,v.speed());st.peakRpm=std::max(st.peakRpm,i.rpm());st.minRpm=std::min(st.minRpm,i.rpm());st.peakSlip=std::max(st.peakSlip,v.assist.maxHighSpeedSlip);
 st.peakDeltaV=std::max(st.peakDeltaV,std::abs(v.U-before.U));st.peakDeltaOmega=std::max(st.peakDeltaOmega,std::abs(i.omega-before.ice.omega));
 ck(std::abs(v.U-before.U)<.1&&std::abs(i.omega-before.ice.omega)<20.,"bounded no speed overwrite",tick);
}
int main(){
 const auto c=course();std::cout<<std::fixed<<std::setprecision(12)<<"mode,tick,speed,rpm,gear,target,phase,clutch,ratio,torque,impulse,engineWork,wheelWork,heat,accumGas,accumFriction,accumClutchHeat,accumWheel,bodyForceResidual\n";
 for(int mode=0;mode<4;mode++){
  Vehicle v;init(v,c,mode==0?0.:mode==1?8.:mode==2?16.:24.,mode<=1?1:mode==2?3:4);
  Stats st;st.e0=.5*Ice::I*v.ice.omega*v.ice.omega;
  int duration=mode==0?240*55:240*9;
  for(int k=0;k<duration;k++){
    if(mode>0){
      if(k==0)ck(v.requestGear(mode==1?2:mode==2?4:5),"manual gear at speed",k);
      if(k==720)ck(v.requestGear(0),"neutral",k);
      if(k==1200)ck(v.requestGear(mode==1?1:mode==2?3:4),"moving downshift",k);
      if(k==1700)ck(v.requestGear(-1),"automatic resume",k);
    }
    if(k==9){Vehicle b=v;ck(!v.requestGear(7)&&std::memcmp(&b,&v,sizeof(v))==0,"invalid gear atomic",k);ck(!v.advance({0,.5,0,-1},c,flat)&&std::memcmp(&b,&v,sizeof(v))==0,"reverse atomic",k);}
    if(mode==3&&k==10){Vehicle b=v;ck(!v.requestGear(1)&&std::memcmp(&b,&v,sizeof(v))==0,"overrev downshift admission",k);}
    double throttle=mode==0?(k<240*42?1.:0.):(k<480?.55:k<1200?0.:.15);
    double brake=mode==0&&k>=240*42?.65:0.;
    auto prior=v;ck(v.advance({0,throttle,brake,1},c,flat),"native step",k);observe(prior,v,st,k);
    auto&t=v.transmission;auto&e=v.ice;
    if(k%24==0||t.gear!=prior.transmission.gear||t.clutch==0&&prior.transmission.clutch!=0)
      std::cout<<mode<<','<<k<<','<<v.U<<','<<e.rpm()<<','<<t.gear<<','<<t.target<<','<<t.shiftTick<<','<<t.clutch<<','<<t.usedRatio<<','<<e.drive[0]<<','<<t.lastImpulse<<','<<t.lastEngineWork<<','<<t.lastWheelWork<<','<<t.lastHeat<<','<<e.gasJ<<','<<e.frictionJ<<','<<e.clutchHeatJ<<','<<e.clutchWheelJ<<','<<v.singleForceResidual<<'\n';
  }
  ck(st.swaps>=3&&st.zero>=19&&st.active>=50,"real gear transitions",mode);
  if(mode==0)ck(v.transmission.upshifts>=3&&v.transmission.downshifts>=1&&v.speed()<.08,"automatic sequence and stop",mode);
  else ck((st.gearMask&1u)!=0,"neutral state occupied",mode);
  std::cerr<<std::setprecision(12)<<"PASS mode="<<mode<<" checks="<<checks<<" ticks="<<v.ticks<<" mask="<<st.gearMask<<" swaps="<<st.swaps<<" ups="<<v.transmission.upshifts<<" downs="<<v.transmission.downshifts<<" zero="<<st.zero<<" ramp="<<st.active<<" peakV="<<st.peakV<<" finalV="<<v.speed()<<" rpmMin="<<st.minRpm<<" rpmMax="<<st.peakRpm<<" maxRollingSlip="<<st.peakSlip<<" cumulativeResidual="<<st.maxResidual<<" passiveResidual="<<v.transmission.maxResidual<<" deltaV="<<st.peakDeltaV<<" deltaCrank="<<st.peakDeltaOmega<<" forceResidual="<<v.singleForceResidual<<" brakeHeat="<<v.assist.brakeHeat<<" shiftHeat="<<v.ice.clutchHeatJ<<"\n";
 }
 // Zero-grip no body propulsion even with explicit gear transitions.
 Vehicle v;init(v,c,0.,1);auto zero=[](V){return Ground{0,31,true,0.};};
 for(int k=0;k<1200;k++){if(k==240)ck(v.requestGear(2),"zero-grip shift",k);if(k==600)ck(v.requestGear(0),"zero-grip neutral",k);ck(v.advance({0,1,0,1},c,zero),"zero-grip step",k);ck(v.speed()==0&&v.X==0&&v.Z==0,"no force injection",k);for(int j=0;j<4;j++)ck(v.fxs[j]==0&&v.fys[j]==0,"zero tangential grip",k);}
 std::cerr<<"PASS zero grip 1200 ticks; no body translation or traction; checks="<<checks<<"\n";
}

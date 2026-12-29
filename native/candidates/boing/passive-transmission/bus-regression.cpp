#include "park.hpp"
#include "race.hpp"
#include <iostream>
#include <iomanip>
#include <cassert>
#include <cstring>
struct Ground{double h;int role;bool valid;double gripScale=1.;};
static race::Course courseFixture(bool circle){
 race::Course c;
 if(circle){for(int j=0;j<180;j++){double a=j*2.*3.141592653589793/180.;c.p.push_back({float(28.*cos(a)),0,float(28.*sin(a))});}}
 else{for(int j=0;j<=20;j++)c.p.push_back({float(-80+j*20),0,0});for(int j=1;j<=4;j++)c.p.push_back({320,0,float(j*20)});for(int j=19;j>=0;j--)c.p.push_back({float(-80+j*20),0,80});for(int j=3;j>0;j--)c.p.push_back({-80,0,float(j*20)});}
 for(size_t j=0;j<c.p.size();j++){c.s.push_back(c.length);c.length+=(c.p[(j+1)%c.p.size()]-c.p[j]).span();}
 return c;
}
static unsigned checks=0;
static void ck(bool pass,const char* label,int tick){++checks;if(!pass){std::cerr<<"FAIL "<<label<<" tick="<<tick<<" check="<<checks<<"\n";abort();}}
int main(int argc,char**argv){
 using namespace race;
 const std::string scenario=argc>1?argv[1]:"split";
 const bool turn=scenario=="turn",reverse=scenario=="reverse",split=scenario=="split",full=scenario=="full",empty=scenario=="empty",rollback=scenario=="rollback",nearfull=scenario=="nearfull",nearempty=scenario=="nearempty";
 Course c=courseFixture(turn);Vehicle v;v.setup(c,0);
 if(!turn){v.X=0;v.Z=0;v.yaw=0;v.lastS=c.nearest(v.pos()).s;}
 double soc=full?1.:empty?0.:nearfull?1.-1e-9:nearempty?1e-9:.7;
 ck(v.configureGenericBus(soc,true),"configured",0);
 auto uniform=[](V){return Ground{0.,31,true,1.};};
 ck(v.initialise(uniform),"initialise",0);
 if(full||nearfull){v.U=4.;for(double& x:v.omega)x=4./v.bus.rad;}
 // Explicit synthetic split-surface grip scales separate from geometry/mapped
 // material role identity. Fixture activates only after initial admission.
 auto ground=[&](V p){return Ground{0.,31,true,split?(p.z<0?.12:1.):1.};};
 if(rollback){
   auto refuse=[&](InputCmd input,auto sampler,const char*label){Vehicle before=v;ck(!v.advance(input,c,sampler),label,0);ck(memcmp(&before,&v,sizeof(Vehicle))==0,"byte rollback",0);};
   refuse({0,.5,0,2},uniform,"invalid selector");
   refuse({0,NAN,0,1},uniform,"invalid command");
   int calls=0;auto invalidFourth=[&](V){calls++;return Ground{0,31,true,calls==4?NAN:1.};};
   refuse({0,.3,0,1},invalidFourth,"invalid fourth grip");
   v.U=3.;for(auto& o:v.omega)o=6.;refuse({0,.4,0,-1},uniform,"moving reverse declined");
   v.U=0.;v.omega[2]=.6;refuse({0,.4,0,-1},uniform,"axle spin interlock");
   v.omega[2]=v.omega[0]=v.omega[1]=v.omega[3]=0;
   ck(v.advance({0,.2,0,-1},c,uniform),"reverse selected at rest",0);
   ck(v.bus.direction==-1&&v.bus.calls==1&&v.ticks==1,"single commit",0);
   std::cerr<<"PASS rollback checks="<<checks<<" bytes="<<sizeof(Vehicle)<<"\n";return 0;
 }
 int duration=turn?40:split?20:reverse?22:(empty||nearempty)?4:10;
 unsigned driveTicks=0,brakeTicks=0,regenTicks=0,reverseTicks=0,unequalBrakeTicks=0,unequalRegenTicks=0,unequalWheelTicks=0,splitLow=0,brakeSplitLow=0;
 double minU=0,maxYaw=0,maxWheelDelta=0,maxClutch=0,maxDiffHeat=0,peakFrontTorque=0,maxWorkResidual=0,maxAggregateResidual=0,minRegenDelta=1e9,maxRegenDelta=0,maxBrakeDelta=0,maxLat=0;
 double maxSteer=0;unsigned refused=0;
 std::cout<<std::fixed<<std::setprecision(12)<<"t,x,z,u,w,yaw,steer,roll,pitch,n0,n1,n2,n3,scale0,scale1,scale2,scale3,w0,w1,w2,w3,driveL,driveR,diffL,diffR,regenL,regenR,fricFL,fricFR,fricL,fricR,usedJ,returnedJ,frictionJ,diffHeatJ,batteryJ,batteryDelta,lossJ,wheelWorkJ,contactWorkJ,wheelResidual,aggregateResidual,ellipseResidual,forceResidual,direction,throttle,brake,off,barrier\n";
 for(int i=0;i<duration*240;i++){
    const double t=i*step;
    double target=turn?(t<25?3.5:0.):split?(t<8?5.:0.):reverse?(t<8?-1.25:0.):0.;
    InputCmd cmd{};
    if(turn){
      auto n=c.nearest(v.pos());auto p=c.at(n.s+6.)-v.pos();
      double angle=wrap(atan2(p.z,p.x)-v.yaw);double desired=atan2(2*v.wheelbase()*sin(angle),std::max(.5,double(p.span())));
      cmd.steer=std::clamp(desired/.49,-.75,.75);
    }
    if(split){
      // Closed straight-course correction using the native steering input;
      // no force/velocity overwrite. Heading error and centre deviation only.
      cmd.steer=std::clamp(-v.yaw*1.9-v.Z*.35,-.55,.55);
    }
    if(full||nearfull)cmd.brake=.55;
    else if(empty||nearempty)cmd.throttle=1.;
    else{
      double e=target-v.U;
      const int sign=reverse?-1:1;cmd.direction=sign;
      cmd.throttle=std::clamp(e*sign*.65,0.,1.);cmd.brake=std::clamp(-e*sign*.36,0.,.65);
      if(target==0.){cmd.throttle=0.;cmd.brake=.5;}
    }
    if(reverse&&i==1200){
      Vehicle before=v;auto invalid=cmd;invalid.direction=1;ck(!v.advance(invalid,c,ground),"moving forward selector rejected",i);ck(memcmp(&before,&v,sizeof(Vehicle))==0,"direction rollback exact",i);refused++;
    }
    const double before=v.bus.stored;
    if(!v.advance(cmd,c,ground)){
       std::cerr<<std::setprecision(15)<<"NATIVE FAIL scenario="<<scenario<<" tick="<<i<<" U="<<v.U<<" X="<<v.X<<" Z="<<v.Z<<" yaw="<<v.yaw<<" battery="<<v.bus.stored<<" omega="<<v.omega[2]<<','<<v.omega[3]<<" control="<<cmd.direction<<' '<<cmd.throttle<<' '<<cmd.brake<<"\n";return 2;
    }
    const auto& b=v.bus;
    ck(b.accounted==4&&b.calls==unsigned(i+1)&&v.ticks==i+1,"single accounting",i);
    ck(b.valid&&std::isfinite(v.U+v.W+v.X+v.Z+v.yaw+b.stored),"finite",i);
    ck(b.stored>=-1e-6&&b.stored<=b.capacity+1e-6,"battery",i);
    ck(std::abs((b.stored-before)-b.batteryDelta)<1e-6,"actual stored delta",i);
    ck(std::abs(b.residual)<1e-8&&b.whResidual<1e-6&&std::abs(b.aggregateWheelResidual)<1e-6,"energy",i);
    ck(b.differentialHeat>=0.&&b.differentialWork<=1e-8&&fabs(b.differentialImpulse)<1e-10&&b.diff[2]==-b.diff[3]&&b.diff[0]==0&&b.diff[1]==0,"passive axle",i);
    ck(b.drive[0]==0&&b.drive[1]==0&&b.regen[0]==0&&b.regen[1]==0,"rear motor only",i);
    ck(v.singleForceResidual<1e-6&&v.maxEllipseExcess<1e-6,"single actual force and ellipse",i);
    ck(v.rejected==0&&v.off==0&&v.barrier==0&&v.invalid==0,"containment preserved",i);
    double workSum=0;
    for(int j=0;j<4;j++){
      ck(v.loads[j]>0&&std::isfinite(v.omega[j]),"wheel contact",i);
      if(!(b.regen[j]>=0&&b.fric[j]>=0&&b.requestedBrake[j]<=b.longLimit[j]+1e-7&&fabs(b.regen[j]+b.fric[j]-b.requestedBrake[j])<1e-7))std::cerr<<std::setprecision(17)<<"wheel "<<j<<" regen "<<b.regen[j]<<" fric "<<b.fric[j]<<" requested "<<b.requestedBrake[j]<<" limit "<<b.longLimit[j]<<" mismatch "<<(b.regen[j]+b.fric[j]-b.requestedBrake[j])<<"\n";
      ck(b.regen[j]>=0&&b.fric[j]>=0&&b.requestedBrake[j]<=b.longLimit[j]+1e-7&&fabs(b.regen[j]+b.fric[j]-b.requestedBrake[j])<1e-7,"exact one brake request",i);
      ck(fabs(b.actualBrakeWork[j]-b.actualRegenWork[j]-b.actualFrictionWork[j])<1e-8,"actual regen/friction partition",i);
      workSum+=b.actualBrakeWork[j];
    }
    ck(fabs(workSum-b.regenWork-b.frictionWork)<1e-8,"aggregate partition",i);
    driveTicks+=b.driveWork>0;regenTicks+=b.regenWork>0;brakeTicks+=b.frictionWork>0;reverseTicks+=v.U<-.04;
    unequalBrakeTicks+=fabs(b.requestedBrake[2]-b.requestedBrake[3])>1.;
    unequalRegenTicks+=fabs(b.regen[2]-b.regen[3])>1.;
    unequalWheelTicks+=fabs(v.omega[2]-v.omega[3])>.05;
    splitLow+=b.surfaceScale[2]<.5||b.surfaceScale[3]<.5;
    brakeSplitLow+=(b.surfaceScale[2]<.5||b.surfaceScale[3]<.5)&&b.regenWork>0;
    minU=std::min(minU,v.U);maxYaw=std::max(maxYaw,fabs(v.yawRate));maxClutch=std::max(maxClutch,fabs(b.diff[2]));
    maxDiffHeat=std::max(maxDiffHeat,b.differentialHeat);maxWheelDelta=std::max(maxWheelDelta,fabs(v.omega[2]-v.omega[3]));
    maxWorkResidual=std::max(maxWorkResidual,b.whResidual);maxAggregateResidual=std::max(maxAggregateResidual,fabs(b.aggregateWheelResidual));
    maxRegenDelta=std::max(maxRegenDelta,fabs(b.regen[2]-b.regen[3]));maxBrakeDelta=std::max(maxBrakeDelta,fabs(b.requestedBrake[2]-b.requestedBrake[3]));maxLat=std::max(maxLat,fabs(v.W));maxSteer=std::max(maxSteer,fabs(v.steer));
    if(i%24==0){std::cout<<v.clock<<','<<v.X<<','<<v.Z<<','<<v.U<<','<<v.W<<','<<v.yaw<<','<<v.steer<<','<<v.state.q[2]<<','<<v.state.q[1];for(double x:v.loads)std::cout<<','<<x;for(double x:b.surfaceScale)std::cout<<','<<x;for(double x:v.omega)std::cout<<','<<x;
     std::cout<<','<<b.drive[2]<<','<<b.drive[3]<<','<<b.diff[2]<<','<<b.diff[3]<<','<<b.regen[2]<<','<<b.regen[3];for(double x:b.fric)std::cout<<','<<x;
     std::cout<<','<<b.driveWork/b.gear/b.motor<<','<<b.regenWork*b.gear*b.motor<<','<<b.frictionWork<<','<<b.differentialHeat<<','<<b.stored<<','<<b.batteryDelta<<','<<b.loss<<','<<b.aggregateWheelDelta<<','<<b.contactWork<<','<<b.whResidual<<','<<b.aggregateWheelResidual<<','<<v.maxEllipseExcess<<','<<v.singleForceResidual<<','<<b.direction<<','<<cmd.throttle<<','<<cmd.brake<<','<<v.off<<','<<v.barrier<<'\n';
    }
 }
 auto& b=v.bus;double balance=b.stored-b.initialStored+b.cumulativeDischarge-b.cumulativeCharge;
 ck(fabs(balance)<.0001,"cumulative battery",duration*240);
 ck(b.peakDraw<=b.maxDriveW+1e-5&&b.peakCharge<=b.maxChargeW+1e-5,"power limits",duration*240);
 if(turn)ck(driveTicks>100&&regenTicks>100&&maxSteer>.05&&maxYaw>.02&&maxWheelDelta>.05&&unequalWheelTicks>100&&v.maxRoll>.001&&v.maxDist<1.2,"actual turn features",duration*240);
 if(split)ck(splitLow>100&&brakeSplitLow>100&&b.coupledTicks>10&&b.cumulativeDifferentialHeat>0&&unequalBrakeTicks>100&&unequalRegenTicks>100&&maxRegenDelta>100&&b.cumulativeCharge>0&&fabs(v.U)<.1,"split traction and regen features",duration*240);
 if(reverse)ck(minU<-.8&&minU>-1.85&&reverseTicks>100&&refused==1&&b.cumulativeDischarge>0&&b.cumulativeCharge>0&&fabs(v.U)<.1,"reverse drive/recovery",duration*240);
 if(full)ck(b.cumulativeCharge==0&&b.cumulativeFriction>0&&b.stored==b.capacity,"full battery braking",duration*240);
 if(nearfull)ck(b.cumulativeCharge>0&&b.cumulativeCharge<=.720001&&b.cumulativeFriction>0,"nearly full",duration*240);
 if(empty)ck(b.cumulativeDischarge==0&&v.maxV==0&&b.stored==0,"empty",duration*240);
 if(nearempty)ck(b.cumulativeDischarge>0&&b.cumulativeDischarge<=.720001&&b.stored>=0,"nearly empty",duration*240);
 std::cerr<<std::setprecision(12)<<"PASS "<<scenario<<" ticks="<<v.ticks<<" checks="<<checks<<" maxV="<<v.maxV<<" minU="<<minU<<" finalU="<<v.U<<" maxSteer="<<maxSteer<<" maxYawRate="<<maxYaw<<" maxRoll="<<v.maxRoll<<" maxPitch="<<v.maxPitch<<" maxDist="<<v.maxDist<<" loadMin="<<v.minLoad<<" loadMax="<<v.maxLoad<<" brakingTicks="<<brakeTicks<<" regenTicks="<<regenTicks<<" driveTicks="<<driveTicks<<" reverseTicks="<<reverseTicks<<" unequalWheelTicks="<<unequalWheelTicks<<" unequalBrakeTicks="<<unequalBrakeTicks<<" unequalRegenTicks="<<unequalRegenTicks<<" splitTicks="<<splitLow<<" splitRegenTicks="<<brakeSplitLow<<" coupledTicks="<<b.coupledTicks<<" maxWheelDeltaRad="<<maxWheelDelta<<" maxClutchNm="<<maxClutch<<" diffHeatJ="<<b.cumulativeDifferentialHeat<<" maxDiffTickHeatJ="<<maxDiffHeat<<" maxRegenDeltaNm="<<maxRegenDelta<<" maxBrakeDeltaNm="<<maxBrakeDelta<<" dischargedJ="<<b.cumulativeDischarge<<" regenJ="<<b.cumulativeCharge<<" fricJ="<<b.cumulativeFriction<<" batteryResidualJ="<<balance<<" wheelResidualJ="<<maxWorkResidual<<" aggregateResidualJ="<<maxAggregateResidual<<" ellipseExcessN="<<v.maxEllipseExcess<<" forceResidualNs="<<v.singleForceResidual<<" peakDrawW="<<b.peakDraw<<" peakChargeW="<<b.peakCharge<<" off="<<v.off<<" barrier="<<v.barrier<<"\n";
}

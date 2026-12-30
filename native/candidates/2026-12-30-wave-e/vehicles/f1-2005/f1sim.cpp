#include "boing.h"
#include <array>
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <stdexcept>
#include <string>
#include <vector>
namespace f1 {
constexpr double g=9.80665,pi=3.141592653589793,dt=1./240.,rho=1.225;
struct Geometry {int year;double wb,frontTrack,rearTrack,frontRadius,rearRadius,frontalArea,frontWing,frontSpan,rearWing,rearSpan,floor,frontWidth=0.,rearWidth=0.;};
struct Priors {
 double noFuelMass,driver,startingFuel, fuelEnergy,efficiency,powerW,torqueNm,finalDrive,driveEfficiency;
 std::array<double,8> gears;
 double rpmIdle,rpmLimit,CdBody,frontWingIncidence,rearWingIncidence,frontWingEfficiency,rearWingEfficiency,frontWingCL0,rearWingCL0,frontWingCd0,rearWingCd0,floorCLbase,floorCdA,clearance,frontDownShare,frontMassShare;
 double tyreMu,wetMu,rolling,brakeTorque,unsprungEach,frontWheelRate,rearWheelRate,frontDamper,rearDamper,tyreRate,travel,frontAntiroll,rearAntiroll;
};
struct Aero {double drag,down,front,rear,CdA,ClA;};
void require(bool v,const char*s){if(!v)throw std::runtime_error(s);}
double clamp(double x,double a,double b){return std::clamp(x,a,b);}
struct Wing {double d,l;};
Wing wing(double area,double span,double deg,double eff,double cl0,double cd0,double yaw){
 double ar=span*span/area; double slope=2*pi/(1+2/(eff*ar));double cl=clamp(cl0+slope*deg*pi/180,0.,1.65);
 cl*=std::pow(std::cos(yaw*pi/180),2);return {area*(cd0+cl*cl/(pi*eff*ar)),area*cl};
}
Aero aero(const Geometry& m,const Priors& p,double speed,double yaw,double height){
 require(speed>=0&&speed<=120&&std::abs(yaw)<=15&&height>=.015&&height<=.15,"aero domain");
 auto a=wing(m.frontWing,m.frontSpan,p.frontWingIncidence,p.frontWingEfficiency,p.frontWingCL0,p.frontWingCd0,yaw);
 auto b=wing(m.rearWing,m.rearSpan,p.rearWingIncidence,p.rearWingEfficiency,p.rearWingCL0,p.rearWingCd0,yaw);
 // Bounded illustrative floor response; no CFD inference. Performance peaks at design height and attenuates toward stall/rise.
 double h=height/p.clearance;double floorGain=std::exp(-.8*(h-1)*(h-1));if(h<.7)floorGain*=clamp(h/.7,.2,1.);
 double fl=m.floor*p.floorCLbase*floorGain*std::pow(std::cos(yaw*pi/180),2);
 double d=m.frontalArea*p.CdBody+a.d+b.d+p.floorCdA*floorGain,down=a.l+b.l+fl;
 double q=.5*rho*speed*speed;
 return {q*d,q*down,q*(a.l+fl*p.frontDownShare),q*(b.l+fl*(1-p.frontDownShare)),d,down};
}
Geometry readGeometry(const char* path){
 std::ifstream f(path);Geometry x{};require(bool(f>>x.year>>x.wb>>x.frontTrack>>x.rearTrack>>x.frontRadius>>x.rearRadius>>x.frontalArea>>x.frontWing>>x.frontSpan>>x.rearWing>>x.rearSpan>>x.floor),"geometry read");
 require(x.year>=1987&&x.year<=2026&&x.wb>=2.0&&x.wb<=4.2&&x.frontTrack>.7&&x.frontTrack<2.2&&x.rearTrack>.7&&x.rearTrack<2.2&&x.frontRadius>.2&&x.frontRadius<.5&&x.rearRadius>.2&&x.rearRadius<.5&&x.frontalArea>.8&&x.frontalArea<3.5&&x.frontWing>.03&&x.frontWing<3&&x.rearWing>.03&&x.rearWing<3&&x.frontSpan>.3&&x.rearSpan>.3&&x.floor>.5&&x.floor<10,"geometry range");
 if(x.year==1998||x.year==2009||x.year==2014){require(bool(f>>x.frontWidth>>x.rearWidth),"period actual tyre widths missing");require(x.frontWidth>=.305&&x.frontWidth<=(x.year!=1998?.355:.380)&&x.rearWidth>=.365&&x.rearWidth<=.380&&x.frontTrack+x.frontWidth<=1.8&&x.rearTrack+x.rearWidth<=1.8,"1998 complete casing/track envelope");}
 if(x.year==1995){require(bool(f>>x.frontWidth>>x.rearWidth),"1995 actual tyre widths");require(x.frontWidth<=.381&&x.rearWidth<=.381&&x.frontTrack+x.frontWidth<=2.0&&x.rearTrack+x.rearWidth<=2.0,"1995 neutral complete width");}
 if(x.year==2005){require(bool(f>>x.frontWidth>>x.rearWidth),"2005 actual tyre widths");require(x.frontWidth>=.305&&x.frontWidth<=.355&&x.rearWidth>=.365&&x.rearWidth<=.380&&x.frontTrack+x.frontWidth<=1.8&&x.rearTrack+x.rearWidth<=1.8,"2005 neutral complete width");}
 if(x.year==2017){require(bool(f>>x.frontWidth>>x.rearWidth),"2017 tyre widths");require(x.frontWidth>=.370&&x.frontWidth<=.385&&x.rearWidth>=.455&&x.rearWidth<=.470&&x.frontTrack+x.frontWidth<=2.0&&x.rearTrack+x.rearWidth<=2.0,"2017 neutral tyre envelope");}
 std::string more;require(!(f>>more),"unexpected fields");return x;
}
struct Surface {
 unsigned sz=0;std::vector<uint8_t> colour,material;uint64_t samples=0;
 void load(const char* path){std::ifstream f(path,std::ios::binary);unsigned char h[16]{};require(bool(f.read((char*)h,16)),"TexMat read");require(!std::memcmp(h,"HACKTX1\0",8)&&h[12]==7&&!h[13]&&!h[14]&&!h[15],"TexMat magic");sz=h[8]+256u*h[9];unsigned sy=h[10]+256u*h[11];require(sz==512&&sy==512,"TexMat role31 512");
 for(unsigned mip=0;mip<7;++mip){const size_t n=sz>>mip,k=n*n;std::vector<uint8_t> c(k*4),m(k*4);require(bool(f.read((char*)c.data(),c.size())&&f.read((char*)m.data(),m.size())),"TexMat mip payload");if(mip==0){colour.swap(c);material.swap(m);}} char extra;require(!f.get(extra),"TexMat trailing bytes");}
 std::array<double,4> sample(double x,double z){++samples;
  auto ix=unsigned(std::floor((x/2.5-std::floor(x/2.5))*sz))&(sz-1),iy=unsigned(std::floor((z/2.5-std::floor(z/2.5))*sz))&(sz-1);const size_t q=4*(iy*sz+ix);return {colour[q]/255.,material[q]/255.,material[q+2]/255.,material[q+3]/255.};}
 // TexMat roughness is optical, not a friction coefficient.
};
struct Track {
 const double straight=620., radius=85.,width=12.,length=2*straight+2*pi*radius;
 struct Pt{double x,z,k,dx,dz;};
 Pt at(double s)const{s=std::fmod(s,length);if(s<0)s+=length;
 if(s<straight)return {s,-radius,0,1,0};
 s-=straight;
 if(s<pi*radius){double a=-pi/2+s/radius;return {straight+radius*std::cos(a),radius*std::sin(a),1/radius,-std::sin(a),std::cos(a)};}
 s-=pi*radius;if(s<straight)return {straight-s,radius,0,-1,0};s-=straight;
 double a=pi/2+s/radius;return {radius*std::cos(a),radius*std::sin(a),1/radius,-std::sin(a),std::cos(a)};
 }
};
void writeTrack(const std::string& path){
 Track t;std::ofstream f(path);f<<"# Closed analytical stadium course, metric role31 tarmac, UV x/z over 2.5m as native RUGID.\n";
 f<<"o closed_course\nusemtl TEEF_TEXMAT_ROLE_31\n"<<std::setprecision(12);
 unsigned n=unsigned(std::ceil(t.length/2.));
 for(unsigned i=0;i<n;i++){auto p=t.at(double(i)/n*t.length);for(int side:{-1,1}){double x=p.x-p.dz*side*t.width/2,z=p.z+p.dx*side*t.width/2;
   f<<"v "<<x<<" 0 "<<z<<"\nvt "<<x/2.5<<' '<<z/2.5<<"\n";}}
 for(unsigned i=0;i<n;i++){unsigned j=(i+1)%n,a=i*2+1,b=i*2+2,c=j*2+1,d=j*2+2;f<<"f "<<a<<'/'<<a<<' '<<b<<'/'<<b<<' '<<d<<'/'<<d<<"\nf "<<a<<'/'<<a<<' '<<d<<'/'<<d<<' '<<c<<'/'<<c<<"\n";}
}
Setup suspension(const Geometry&m,const Priors&p,double totalMass){
 Setup s{};require(boing_preset(TRACK,&s)!=0,"boing preset");s.mass=totalMass-4*p.unsprungEach;s.front=m.wb*(1-p.frontMassShare);s.rear=m.wb*p.frontMassShare;
 s.height=.32;s.pitch_inertia=s.mass*.21*m.wb*m.wb;s.roll_inertia=s.mass*.17*std::pow((m.frontTrack+m.rearTrack)/2,2);s.track[0]=m.frontTrack;s.track[1]=m.rearTrack;s.bar[0]=p.frontAntiroll;s.bar[1]=p.rearAntiroll;
 auto linear=[](double k,double ref){return Curve{ref,k*ref*.5,k*ref,k*ref*2};};
 for(int i=0;i<4;i++){auto&w=s.wheel[i];const bool front=i<2;w.spring=linear(front?p.frontWheelRate:p.rearWheelRate,.08);w.compression=linear(front?p.frontDamper:p.rearDamper,.5);w.rebound=linear((front?p.frontDamper:p.rearDamper)*1.1,.5);w.tyre=linear(p.tyreRate,.04);w.mass=p.unsprungEach;w.ratio=1;w.bump=p.travel;w.droop=p.travel*1.1;w.stop=100*(front?p.frontWheelRate:p.rearWheelRate);w.heat_capacity=40*p.unsprungEach;w.cooling=.4*p.unsprungEach;}
 return s;
}
// Verified 2026 Issue21 C5.2.3/C5.2.7–10. Motor limits are electrical DC;
// efficiency and torque curve below are scenario assumptions, not measured power unit data.
constexpr double SOC_MAX=4e6,HARVEST_LAP=8.5e6,DC_ABS=350e3,MOTOR_EFF=.94,REGEN_EFF=.90;
double dcLimit26(double v_mps){double v=v_mps*3.6;double kW=v<340?1800-5*v:v<345?6900-20*v:0;return 1000*clamp(kW,0.,350.);}
double chemLimit26(double rpm){return (rpm<10500?(.27*rpm+165.):3000.)*1e6/3600.;}
inline bool iceOnly(int year){return year==1987||year==1995||year==2005||year==1998||year==2009;}
double dcLimit(int year,double v){return iceOnly(year)?0.:year==2026?dcLimit26(v):120e3/MOTOR_EFF;}
double chemicalLimit(int year,double rpm,double fuelEnergy){
 return year==2009?1.60e6:(year==1998||year==1995||year==2005)?1.65e6:year==1987?1.8e6:year==2026?chemLimit26(rpm):(rpm<10500?(.009*rpm+5.5):100.)*fuelEnergy/3600.;
}
double harvestPerLap(int year){return iceOnly(year)?0.:year==2026?8.5e6:2e6;}
double dischargePerLap(int year){return iceOnly(year)?0.:year==2026?std::numeric_limits<double>::infinity():4e6;}
double motorTorqueLimit(int year){return iceOnly(year)?0.:year==2026?280.:200.;}
double recoveryStoragePerSec(int year){return iceOnly(year)?0.:year==2026?DC_ABS:120e3*REGEN_EFF;}
struct Engine {double iceForce,motorForce,rpm,chemicalW,electricalW;int gear;double total()const{return iceForce+motorForce;}};
Engine engine(const Geometry& m,const Priors&p,double speed,double throttle,double fuel,double battery,double dischargeLeft){
 Engine best{};for(unsigned i=0;i<p.gears.size();++i){if(p.gears[i]<=0.)continue;
  const double ratio=p.gears[i]*p.finalDrive;double rpm=std::max(p.rpmIdle,speed/m.rearRadius*ratio*60/(2*pi));if(rpm>p.rpmLimit)continue;
  const double w=rpm*2*pi/60;
  double chem=std::min(chemicalLimit(m.year,rpm,p.fuelEnergy),fuel*p.fuelEnergy/dt)*throttle;
  const double available=std::min(p.powerW,chem*p.efficiency);
  const double iceT=std::min(p.torqueNm*throttle,available/w);
  const double powerDenom=std::max(.15,speed+50*dt);
  double iF=std::min(iceT*ratio*p.driveEfficiency/m.rearRadius,available*p.driveEfficiency/powerDenom);
  double dc=std::min({dcLimit(m.year,speed+50*dt)*throttle,battery/dt,dischargeLeft/dt});
  const double motorT=std::min(motorTorqueLimit(m.year)*throttle,dc*MOTOR_EFF/w);
  double mF=std::min(motorT*ratio*p.driveEfficiency/m.rearRadius,dc*MOTOR_EFF*p.driveEfficiency/powerDenom);
  if(iF+mF>best.total())best={iF,mF,rpm,chem,dc,int(i+1)};
 }return best;
}
struct Summary {unsigned ticks=0,laps=0;double seconds=0,maxSpeed=0,maxAccel=0,maxBraking=0,maxAy=0,maxPitch=0,maxRoll=0,maxLoad=0,minLoad=1e9,fuelUsed=0,distance=0,gripResidual=0,energyResidual=0,traceSum=0,roughMean=0, batteryUsed=0, batteryHarvested=0, energySocResidual=0, chemicalBoundResidual=0, dcBoundResidual=0, lapHarvestPeak=0, lapDischargePeak=0, batteryFinal=0,minHeight=1e9,maxHeight=0;unsigned bottomClamp=0;};
Summary race(const Geometry&m,const Priors&p,Surface& surf,bool wet,const std::string& path){
  Track t;State b{};Input previous{};for(auto& h:previous.health)h=1;
  Output out{};double s=0,v=20.,fuel=p.startingFuel,ax=0.,lastAy=0.,oldFront=0.,oldRear=0.,battery=(iceOnly(m.year)?0.:SOC_MAX),lapHarvest=0.,lapDischarge=0.;unsigned priorLap=0;Summary R;double mu=wet?p.wetMu:p.tyreMu;
  std::ofstream csv;if(!path.empty()){csv.open(path);csv<<"time_s,distance_m,x_m,z_m,speed_mps,gear,rpm,fuel_kg,aero_drag_N,aero_down_N,front_normal_N,rear_normal_N,pitch,roll,grip_residual_N,texmat_roughness,battery_J,chemical_W,motor_DC_W,harvest_DC_W,ride_height_m\n"<<std::setprecision(10);}
  auto speedLimit=[&](double height){
   // Conservative reference envelope, with aero and a 12% reserve.
   double lo=0,hi=110;for(int i=0;i<35;++i){double u=(lo+hi)*.5;double mass=p.noFuelMass+fuel;double n=mass*g+aero(m,p,u,0,height).down;
      if(mass*u*u/t.radius<mu*n*.72)lo=u;else hi=u;}return std::min(lo,95.);};
  // Patched Boing opt-in purely external axle load path. Legacy step is unchanged.
  auto cfg=suspension(m,p,p.noFuelMass+fuel);for(int i=0;i<480;++i)require(boing_step(&cfg,&b,&previous,&previous,dt,&out)!=0,"suspension settle");
  const unsigned N=240*300;
  for(unsigned i=0;i<N&&s<t.length*2.;++i){
   double mass=p.noFuelMass+fuel;auto pt=t.at(s);double ay=v*v*pt.k;std::array<double,4> tex{};
   // Sample each actual contact position, using analytic centreline tangent (native X/Z), axle offset + signed track.
   for(int j=0;j<4;++j){double arm=j<2?m.wb*(1-p.frontMassShare):-m.wb*p.frontMassShare;
    double side=(j%2?1.:-1.)*.5*(j<2?m.frontTrack:m.rearTrack);
    auto q=surf.sample(pt.x+pt.dx*arm-pt.dz*side,pt.z+pt.dz*arm+pt.dx*side);
    for(int k=0;k<4;k++)tex[k]+=.25*q[k];
    require(std::abs(side)+((m.year==1995||m.year==2005||m.year==1998||m.year==2009||m.year==2017)?(j<2?m.frontWidth:m.rearWidth)*.5:.3)<t.width*.5,"tire inside tarmac envelope");
   }
   R.roughMean+=tex[2];
   double rawHeight=p.clearance+b.q[0];R.minHeight=std::min(R.minHeight,rawHeight);R.maxHeight=std::max(R.maxHeight,rawHeight);if(rawHeight<.015||rawHeight>.15)++R.bottomClamp;double height=clamp(rawHeight,.015,.15);auto a=aero(m,p,v,0.,height);double lateralDemand=mass*ay;double target=pt.k>0?speedLimit(height):100.;
   double nextCurveDistance=0;
   if(pt.k==0){double pos=std::fmod(s,t.length);nextCurveDistance=pos<t.straight?t.straight-pos:t.length-t.straight; if(pos>t.straight)nextCurveDistance=t.straight+pi*t.radius+t.straight-pos;
   double cv=speedLimit(height);target=std::min(target,std::sqrt(cv*cv+2*5.2*std::max(0.,nextCurveDistance-8.))); }
   Input in{};in.ax=ax;in.ay=lastAy;for(auto& h:in.health)h=1;
   cfg=suspension(m,p,mass);require(boing_step_aero(&cfg,&b,&previous,&in,dt,&out,oldFront,oldRear,a.front,a.rear)!=0,"boing aero step");previous=in;oldFront=a.front;oldRear=a.rear;
   double nf=std::max(0.,out.normal[0]+out.normal[1]),nr=std::max(0.,out.normal[2]+out.normal[3]);
   double normal=nf+nr;
   // Independent load-sensitive tyre scenario. Reference static wheel load, no measured tyre curve.
   double cap[4]{},reference=mass*g/4.;
   for(int j=0;j<4;j++){double n=std::max(0.,out.normal[j]);double scale=n>0?clamp(1-.045*std::log(n/reference),.72,1.12):1.;cap[j]=mu*scale*n;}
   double cf=cap[0]+cap[1],cr=cap[2]+cap[3];
   double frontShare=cf/(cf+cr);
   double lateralFront=lateralDemand*frontShare,lateralRear=lateralDemand*(1-frontShare);
   double frontLong=std::sqrt(std::max(0.,cf*cf-lateralFront*lateralFront));
   double rearLong=std::sqrt(std::max(0.,cr*cr-lateralRear*lateralRear));
   double cmd=clamp((target-v)*1.4,-1.,1.);auto e=engine(m,p,v,std::max(0.,cmd),fuel,battery,std::max(0.,dischargePerLap(m.year)-lapDischarge));
   double drive=std::min(e.total(),rearLong);
   double brake=cmd<0?std::min(frontLong+rearLong,-cmd*4*p.brakeTorque/((m.frontRadius+m.rearRadius)*.5)):0.;
   double rolling=normal*p.rolling;
   double force=drive-brake-a.drag-rolling;double dv=force/mass*dt;double nv=std::max(0.,v+dv);ax=(nv-v)/dt;lastAy=ay;
   double ds=(nv+v)*.5*dt,actualWork=force*ds,kinetic=.5*mass*(nv*nv-v*v);R.energyResidual=std::max(R.energyResidual,std::abs(kinetic-actualWork));
   double iShare=e.total()>0?e.iceForce/e.total():0.;
   double chemicalJ=drive*ds*iShare/(p.driveEfficiency*p.efficiency);
   double electricJ=drive*ds*(1-iShare)/(p.driveEfficiency*MOTOR_EFF);
   // Conservative limiting: brake rear share <= rear friction capacity, recovered energy included in already dissipated work.
   double rearBrake=(frontLong+rearLong)>0?brake*rearLong/(frontLong+rearLong):0;
   double harvest=std::min({rearBrake*ds*REGEN_EFF*p.driveEfficiency,SOC_MAX-battery+electricJ,recoveryStoragePerSec(m.year)*dt,harvestPerLap(m.year)-lapHarvest});
   require(harvest>=-1e-8&&electricJ<=battery+1e-7,"battery validity");
   battery=clamp(battery+harvest-electricJ,0.,SOC_MAX);lapHarvest+=harvest;lapDischarge+=electricJ;
   R.batteryUsed+=electricJ;R.batteryHarvested+=harvest;
   R.energySocResidual=std::max(R.energySocResidual,std::abs((iceOnly(m.year)?0.:SOC_MAX)-R.batteryUsed+R.batteryHarvested-battery));
   R.chemicalBoundResidual=std::max(R.chemicalBoundResidual,chemicalJ/dt-chemicalLimit(m.year,e.rpm,p.fuelEnergy));
   R.dcBoundResidual=std::max(R.dcBoundResidual,electricJ/dt-dcLimit(m.year,nv));R.lapHarvestPeak=std::max(R.lapHarvestPeak,lapHarvest);R.lapDischargePeak=std::max(R.lapDischargePeak,lapDischarge);
   double fuelDelta=chemicalJ/p.fuelEnergy;
   fuel=std::max(0.,fuel-fuelDelta);s+=ds;v=nv;
   if(unsigned(s/t.length)>priorLap){priorLap=unsigned(s/t.length);lapHarvest=lapDischarge=0.;}
   double frontBrake=brake-rearBrake;double excess=std::max({0.,std::hypot(drive-rearBrake,lateralRear)-cr,std::hypot(frontBrake,lateralFront)-cf});R.gripResidual=std::max(R.gripResidual,excess);
   R.ticks=i+1;R.maxSpeed=std::max(R.maxSpeed,v);R.maxAccel=std::max(R.maxAccel,ax);R.maxBraking=std::max(R.maxBraking,-ax);R.maxAy=std::max(R.maxAy,ay);R.maxPitch=std::max(R.maxPitch,std::abs(b.q[1]));R.maxRoll=std::max(R.maxRoll,std::abs(b.q[2]));R.maxLoad=std::max(R.maxLoad,std::max(nf,nr));R.minLoad=std::min(R.minLoad,std::min(nf,nr));R.traceSum+=v+nf*.0001+fuel*1e-5;
   if(i%24==0&&csv)csv<<i*dt<<','<<s<<','<<pt.x<<','<<pt.z<<','<<v<<','<<e.gear<<','<<e.rpm<<','<<fuel<<','<<a.drag<<','<<a.down<<','<<nf<<','<<nr<<','<<b.q[1]<<','<<b.q[2]<<','<<excess<<','<<tex[2]<<','<<battery<<','<<chemicalJ/dt<<','<<electricJ/dt<<','<<harvest/dt<<','<<height<<'\n';
   require(std::isfinite(v+s+fuel+nf+nr)&&v<=112&&nf>0&&nr>0,"nonfinite or contact loss");
  }
  R.distance=s;R.laps=unsigned(s/t.length);R.seconds=R.ticks*dt;R.fuelUsed=p.startingFuel-fuel;R.batteryFinal=battery;R.roughMean/=R.ticks;return R;
}

struct Straight {double time30to200=0,brake200to0=0,brakeDistance=0,peakAcceleration=0,peakBraking=0,fuelUsed=0,workResidual=0,gripResidual=0,peakChemical=0,peakDc=0;unsigned ticks=0;};
Straight straightBench(const Geometry&m,const Priors&p,bool wet){
 double mu=wet?p.wetMu:p.tyreMu,v=30./3.6,fuel=p.startingFuel,battery=(iceOnly(m.year)?0.:SOC_MAX),ax=0,oldF=0,oldR=0,release=0.;bool braking=false;State state{};Input last{};for(double& h:last.health)h=1.;Output bo{};Straight x{};
 auto cfg=suspension(m,p,p.noFuelMass+fuel);for(int i=0;i<480;i++)require(boing_step(&cfg,&state,&last,&last,dt,&bo),"bench settle");
 for(unsigned tick=0;tick<240*90;++tick){
  double mass=p.noFuelMass+fuel;const auto a=aero(m,p,v,0,clamp(p.clearance+state.q[0],.015,.15));
  Input in{};for(double& h:in.health)h=1.;in.ax=ax;
  cfg=suspension(m,p,mass);require(boing_step_aero(&cfg,&state,&last,&in,dt,&bo,oldF,oldR,a.front,a.rear),"bench suspension");last=in;oldF=a.front;oldR=a.rear;
  double cap[4],ref=mass*g/4.,normal=0;for(int i=0;i<4;i++){double n=std::max(0.,bo.normal[i]);cap[i]=n*mu*(n>0?clamp(1-.045*std::log(n/ref),.72,1.12):1.);normal+=n;}
  double cf=cap[0]+cap[1],cr=cap[2]+cap[3];auto e=engine(m,p,v,braking?0.:1.,fuel,battery,std::max(0.,dischargePerLap(m.year)-release));double drive=braking?0:std::min(cr,e.total());
  double brake=braking?std::min(cf+cr,4*p.brakeTorque/((m.frontRadius+m.rearRadius)*.5)):0.;
  double F=drive-brake-a.drag-normal*p.rolling;
  double step=dt;
  if(F<0&&v+F/mass*step<0)step=-v*mass/F; // exact velocity-zero endpoint, don't count overshoot
  if(!braking&&F>0&&v+F/mass*step>200./3.6)step=(200./3.6-v)*mass/F;
  double nv=std::max(0.,v+F/mass*step),ds=(nv+v)*.5*step;ax=step>0?(nv-v)/step:0.;
  double share=e.total()>0?e.iceForce/e.total():0;
  double chemicalJ=drive*ds*share/(p.driveEfficiency*p.efficiency),electricJ=drive*ds*(1-share)/(p.driveEfficiency*MOTOR_EFF);
  // Full-brake fixture uses friction braking only; regen is tested on circuit, not duplicated here.
  require(electricJ<=battery+1e-7&&chemicalJ<=fuel*p.fuelEnergy+1e-7,"bench energy");
  battery=clamp(battery-electricJ,0.,SOC_MAX);release+=electricJ;fuel-=chemicalJ/p.fuelEnergy;
  x.peakChemical=std::max(x.peakChemical,step>0?chemicalJ/step:0.);x.peakDc=std::max(x.peakDc,step>0?electricJ/step:0.);
  x.workResidual=std::max(x.workResidual,std::abs(.5*mass*(nv*nv-v*v)-F*ds));x.gripResidual=std::max({x.gripResidual,drive-cr,brake-cf-cr,0.});
  if(braking){x.brakeDistance+=ds;x.brake200to0+=step;x.peakBraking=std::max(x.peakBraking,-ax);}else{x.time30to200+=step;x.peakAcceleration=std::max(x.peakAcceleration,ax);}
  v=nv;x.ticks=tick+1;
  if(!braking&&v>=200./3.6-1e-8){braking=true;v=200./3.6;}
  else if(braking&&v<1e-8){x.fuelUsed=p.startingFuel-fuel;return x;}
 }
 throw std::runtime_error("bench timed out");
}
} // namespace
int main(int argc,char**argv){
 using namespace f1;try{
 require(argc==4,"usage: f1sim geometry.txt tarmac.texmat output-prefix");auto m=readGeometry(argv[1]);require(m.year==2026||m.year==2022||m.year==1987||m.year==1995||m.year==2005||m.year==1998||m.year==2009||m.year==2014||m.year==2017,"1987–2026 supported source scenarios only");
 // 2026 Issue21 C4.1 other sessions: 724 kg + supplier nominal tyre mass (not verified). 42kg is an explicit NTM scenario, NOT measured. 82kg driver+ballast included in total; no double count.
 // C5.2.3/C5.2.7–10 bounds are encoded above. All other numerical parameters are scenario priors.
 Priors p{724+42,82,35,43e6,.48,400000.,420,4.1,.90,
 {2.85,2.2,1.75,1.44,1.22,1.05,.93,.83},5500,15000,.76,8.,12.,.82,.76,.65,.8,.045,.055,.72,.14,.050,.42,.45,1.75,1.02,.015,2500.,19.,135000.,155000.,4600.,5000.,650000.,.055,32000.,38000.};
 if(m.year==2022){p.noFuelMass=798.;p.driver=80.;p.powerW=560000.;p.torqueNm=480.;p.efficiency=.46;/* H omitted, rolling start only. */}
 if(m.year==1987){
  // 545 kg selected dry chassis mass + explicit 75kg driver; 540kg rule excludes driver. 
  // 45kg fuel is a small circuit-test load, not regulatory tank capacity. No MGU, no regen.
  // 4 bar absolute manifold limit is documented but no calibrated boost solver. All performance priors not FIA caps.
  p.noFuelMass=545.+75.;p.driver=75.;p.startingFuel=45.;p.powerW=510000.;p.torqueNm=440.;p.efficiency=.34;p.finalDrive=4.05;p.driveEfficiency=.89;
  p.gears={2.85,2.15,1.65,1.33,1.10,.91,0,0};p.rpmIdle=4400.;p.rpmLimit=12500.;
  p.CdBody=.86;p.frontWingIncidence=10.;p.rearWingIncidence=18.;p.floorCLbase=.16;p.floorCdA=.07;p.clearance=.065;p.frontMassShare=.42;p.frontDownShare=.44;
  p.tyreMu=1.48;p.wetMu=.86;p.rolling=.019;p.brakeTorque=1700.;p.unsprungEach=17.;p.frontWheelRate=105000.;p.rearWheelRate=125000.;p.frontDamper=3900.;p.rearDamper=4250.;p.tyreRate=430000.;p.travel=.065;
 }
 if(m.year==1998){
  // Independent 1998 NA V10 scenario. FIA Art4.1 600kg incl driver, Art5.2 3L, no forced induction.
  // 605kg incl 75kg driver with 40kg fuel; all force/engine/tyre priors illustrative, not OEM data.
  // Ideal bounded friction is analytical envelope, NOT ABS/traction control or actual driver.
  p.noFuelMass=605.;p.driver=75.;p.startingFuel=40.;p.powerW=550000.;p.torqueNm=380.;p.efficiency=.35;p.finalDrive=4.5;p.driveEfficiency=.90;
  p.gears={2.85,2.18,1.68,1.35,1.11,.91,0,0};p.rpmIdle=4800.;p.rpmLimit=16000.;
  p.CdBody=.81;p.frontWingIncidence=10.;p.rearWingIncidence=15.;p.floorCLbase=.26;p.floorCdA=.08;p.clearance=.060;p.frontMassShare=.43;p.frontDownShare=.42;
  p.tyreMu=1.40;p.wetMu=.83;p.rolling=.018;p.brakeTorque=1900.;p.unsprungEach=17.5;p.frontWheelRate=135000.;p.rearWheelRate=155000.;p.frontDamper=4100.;p.rearDamper=4500.;p.tyreRate=480000.;p.travel=.062;
 }
 if(m.year==2009){
  // Non-KERS illustrative naturally aspirated 2.4L V8 per FIA 17 March 2009 Art 5.1.
  // 610kg dry including 75kg driver + 40kg test fuel. No measured power, tyre or drag claims.
  p.noFuelMass=610.;p.driver=75.;p.startingFuel=40.;p.powerW=545000.;p.torqueNm=315.;p.efficiency=.35;p.finalDrive=4.70;p.driveEfficiency=.90;
  p.gears={2.95,2.22,1.76,1.46,1.23,1.05,.91,0};p.rpmIdle=5200.;p.rpmLimit=18000.;
  p.CdBody=.75;p.frontWingIncidence=8.;p.rearWingIncidence=16.;p.floorCLbase=.23;p.floorCdA=.075;p.clearance=.060;p.frontMassShare=.44;p.frontDownShare=.43;
  p.tyreMu=1.49;p.wetMu=.82;p.rolling=.017;p.brakeTorque=2000.;p.unsprungEach=17.5;p.frontWheelRate=150000.;p.rearWheelRate=170000.;p.frontDamper=4350.;p.rearDamper=4650.;p.tyreRate=510000.;p.travel=.060;
 }
 if(m.year==2014){
  // FIA 2014 Art4.1 691kg dry including driver; Art4.2 314kg front and 370kg rear minimum.
  // 700kg illustrative dry total, with 75kg driver included, front 322kg rear378kg. 40kg isolated test fuel.
  // 1.6L turbo V6, 8 forward ratios, 15000rpm cap, 120kW MGU-K mechanical via existing bounded hybrid model.
  p.noFuelMass=700.;p.driver=75.;p.startingFuel=40.;p.powerW=500000.;p.torqueNm=430.;p.efficiency=.43;p.finalDrive=4.3;p.driveEfficiency=.90;
  p.gears={3.1,2.35,1.88,1.55,1.31,1.12,.97,.85};p.rpmIdle=4300.;p.rpmLimit=15000.;
  p.CdBody=.72;p.frontWingIncidence=8.;p.rearWingIncidence=15.;p.floorCLbase=.24;p.floorCdA=.075;p.clearance=.060;p.frontMassShare=.46;p.frontDownShare=.44;
  p.tyreMu=1.50;p.wetMu=.82;p.rolling=.017;p.brakeTorque=2200.;p.unsprungEach=18.;p.frontWheelRate=155000.;p.rearWheelRate=175000.;p.frontDamper=4400.;p.rearDamper=4800.;p.tyreRate=520000.;p.travel=.060;
 }
 if(m.year==2017){
  // Selected period 728kg minimum per Art4, illustrative 730kg loaded driver chassis, 40kg test fuel.
  p.noFuelMass=730.;p.driver=75.;p.startingFuel=40.;p.powerW=550000.;p.torqueNm=455.;p.efficiency=.45;p.finalDrive=4.28;p.driveEfficiency=.90;
  p.gears={3.1,2.35,1.88,1.55,1.31,1.12,.97,.85};p.rpmIdle=4300.;p.rpmLimit=15000.;
  p.CdBody=.77;p.frontWingIncidence=10.;p.rearWingIncidence=16.;p.floorCLbase=.40;p.floorCdA=.09;p.clearance=.060;p.frontMassShare=.46;p.frontDownShare=.44;
  p.tyreMu=1.63;p.wetMu=.90;p.rolling=.018;p.brakeTorque=2300.;p.unsprungEach=19.;p.frontWheelRate=160000.;p.rearWheelRate=190000.;p.frontDamper=4500.;p.rearDamper=5000.;p.tyreRate=550000.;p.travel=.058;
 }
 if(m.year==1995){
 // 595kg regulatory minimum, illustrative 600kg scenario incl driver and 40kg starting fuel.
 p.noFuelMass=600.;p.driver=75.;p.startingFuel=40.;p.powerW=510000.;p.torqueNm=325.;p.efficiency=.31;p.finalDrive=4.75;p.driveEfficiency=.91;
 p.gears={3.0,2.18,1.70,1.39,1.16,1.0};p.rpmIdle=4200.;p.rpmLimit=16500.;
 p.CdBody=.83;p.frontWingIncidence=8.;p.rearWingIncidence=14.;p.floorCLbase=.40;p.floorCdA=.10;p.clearance=.060;p.frontMassShare=.45;p.frontDownShare=.43;
 p.tyreMu=1.50;p.wetMu=.81;p.rolling=.018;p.brakeTorque=1850.;p.unsprungEach=17.;p.frontWheelRate=104000.;p.rearWheelRate=135000.;p.frontDamper=3500.;p.rearDamper=4300.;p.tyreRate=270000.;p.travel=.055;
 }
 if(m.year==2005){
 // 605kg qualifying minimum, 600kg at other events. 605 including 75kg driver + 55kg start fuel chosen scenario.
 p.noFuelMass=605.;p.driver=75.;p.startingFuel=55.;p.powerW=635000.;p.torqueNm=345.;p.efficiency=.31;p.finalDrive=5.1;p.driveEfficiency=.92;
 p.gears={3.05,2.38,1.91,1.58,1.34,1.16,1.0};p.rpmIdle=4300.;p.rpmLimit=19000.;
 p.CdBody=.72;p.frontWingIncidence=9.;p.rearWingIncidence=15.;p.floorCLbase=.44;p.floorCdA=.11;p.clearance=.060;p.frontMassShare=.465;p.frontDownShare=.425;
 p.tyreMu=1.60;p.wetMu=.82;p.rolling=.016;p.brakeTorque=2050.;p.unsprungEach=17.;p.frontWheelRate=112000.;p.rearWheelRate=143000.;p.frontDamper=3700.;p.rearDamper=4500.;p.tyreRate=280000.;p.travel=.055;
 }
 Surface surf;surf.load(argv[2]);writeTrack(std::string(argv[3])+"-track.obj");std::ofstream sweep(std::string(argv[3])+"-aero.csv");sweep<<"speed_mps,yaw_deg,ride_height_m,drag_N,downforce_N,front_N,rear_N,CdA,ClA\n"<<std::setprecision(10);
 unsigned checks=0;auto check=[&](bool b,const char*s){++checks;require(b,s);};
 for(double h:{.035,.05,.075})for(double yaw:{-10.,0.,10.})for(double v:{0.,20.,40.,60.,80.,100.}){
  auto a=aero(m,p,v,yaw,h);check(a.drag>=0&&a.down>=0&&std::abs(a.front+a.rear-a.down)<1e-8,"aero forces");if(v==0)check(a.drag==0&&a.down==0,"zero wind");sweep<<v<<','<<yaw<<','<<h<<','<<a.drag<<','<<a.down<<','<<a.front<<','<<a.rear<<','<<a.CdA<<','<<a.ClA<<'\n';
 }
 auto a=aero(m,p,40,0,.05),b=aero(m,p,80,0,.05);check(std::abs(b.drag-4*a.drag)<1e-8&&std::abs(b.down-4*a.down)<1e-8,"q scaling");
 auto dry=race(m,p,surf,false,std::string(argv[3])+"-dry.csv");auto wet=race(m,p,surf,true,std::string(argv[3])+"-wet.csv");
 auto replay=race(m,p,surf,false,"");check(!std::memcmp(&dry,&replay,sizeof dry),"deterministic summary");
 check(dry.laps>=2&&wet.laps>=2,"closed circuit completion");if(iceOnly(m.year)){check(dry.batteryUsed==0&&dry.batteryHarvested==0&&dry.batteryFinal==0,"period ICE only");check(wet.batteryUsed==0&&wet.batteryHarvested==0&&wet.batteryFinal==0,"period wet ICE only");}check(wet.seconds>dry.seconds,"wet traction regression");check(dry.gripResidual<1e-4&&wet.gripResidual<1e-4,"grip envelope");check(dry.energyResidual<1e-6&&wet.energyResidual<1e-6,"step mechanical work identity");
 for(const auto& x:{dry,wet}){check(x.energySocResidual<1e-6,"SOC accounting");check(x.chemicalBoundResidual<1e-5,"chemical power bound");check(x.dcBoundResidual<1e-5,"electrical speed bound");check(x.lapHarvestPeak<=harvestPerLap(m.year)+1e-5,"lap harvest bound");check(x.lapDischargePeak<=dischargePerLap(m.year)+1e-5,"lap discharge bound");check(x.batteryFinal>=0&&x.batteryFinal<=SOC_MAX,"battery final");check(x.bottomClamp==0,"floor domain within analytical envelope");}
 check(dcLimit26(345./3.6)==0&&dcLimit26(340./3.6)==100000&&dcLimit26(0)==350000,"2026 DC limit breakpoints");check(std::abs(chemLimit26(10500)-833333.333333333)<1e-6,"2026 chemical upper cap");check(std::abs(chemicalLimit(2022,10500,p.fuelEnergy)*3600/p.fuelEnergy-100)<1e-9,"2022 mass-flow cap");

 auto show=[](const char* name,Summary x){std::cout<<name<<" ticks="<<x.ticks<<" laps="<<x.laps<<" seconds="<<x.seconds<<" distance_m="<<x.distance<<" max_mps="<<x.maxSpeed<<" max_ax="<<x.maxAccel<<" max_brake="<<x.maxBraking<<" max_ay="<<x.maxAy<<" pitch="<<x.maxPitch<<" roll="<<x.maxRoll<<" axle_normal_range=["<<x.minLoad<<','<<x.maxLoad<<"] fuel_kg="<<x.fuelUsed<<" grip_residual_N="<<x.gripResidual<<" work_residual_J="<<x.energyResidual<<" rough_mean="<<x.roughMean<<" battDrawJ="<<x.batteryUsed<<" battHarvestJ="<<x.batteryHarvested<<" battFinalJ="<<x.batteryFinal<<" SOCResidualJ="<<x.energySocResidual<<" chemResidualW="<<x.chemicalBoundResidual<<" dcResidualW="<<x.dcBoundResidual<<" maxHarvestLapJ="<<x.lapHarvestPeak<<" maxDischargeLapJ="<<x.lapDischargePeak<<" height_m=["<<x.minHeight<<","<<x.maxHeight<<"] floor_domain_clamps="<<x.bottomClamp<<"\n";};
 auto sd=straightBench(m,p,false),sw=straightBench(m,p,true);
 check(sw.time30to200>sd.time30to200&&sw.brakeDistance>sd.brakeDistance,"wet straight slower");
 for(auto x:{sd,sw}){check(x.workResidual<1e-6&&x.gripResidual<1e-6,"straight work/grip identity");}
 std::cout<<std::setprecision(10);show("dry",dry);show("wet",wet);
 auto ss=[](const char*n,Straight x){std::cout<<n<<" 30to200kmh_s="<<x.time30to200<<" 200to0kmh_s="<<x.brake200to0<<" stopping_distance_m="<<x.brakeDistance<<" peak_ax_mps2="<<x.peakAcceleration<<" peak_brake_mps2="<<x.peakBraking<<" fuel_kg="<<x.fuelUsed<<" work_residual_J="<<x.workResidual<<" grip_residual_N="<<x.gripResidual<<" ticks="<<x.ticks<<"\n";};ss("straight_dry",sd);ss("straight_wet",sw);std::cout<<"PASS "<<checks<<" aggregate checks, three circuit runs (one exact dry replay), "<<surf.samples<<" actual tarmac TexMat reads\n";
 return 0;}catch(std::exception&e){std::cerr<<"FAIL "<<e.what()<<"\n";return 1;}
}

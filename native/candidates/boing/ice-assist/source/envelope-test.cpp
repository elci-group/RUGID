#include <cassert>
#include "render.hpp"
#include "east_terrain.hpp"
#include "route-surfaces.hpp"
#include "race.hpp"
#include <iostream>
#include <iomanip>
#include <cstring>
#include <random>
#include <chrono>
double now(){return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count();}
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using namespace race;
struct Sample{double h;int role;bool valid;double gripScale=1.;};
struct Obs{double vmax=0,rpmmin=1e9,maxSlip=0;unsigned preExisting=0;};
int main(){
 // Independent analytic actuator check against alternate implementation
 // of exact one-step impulse + combined tyre force: no write to plant.
 std::mt19937_64 prng(733287);std::uniform_real_distribution<double> one(0.,1.);
 double most=0,monotonic=0;unsigned tc=0,abs=0,drag=0,checks=0;
 auto independent=[](const IceContact&c,double drive,double brake){
   double Jdrive=drive*step, Jbrake=std::min(brake*step,std::abs(Ice::wheelI*c.w+Jdrive));
   double J=Ice::wheelI*c.w+Jdrive;
   double free=(J-std::copysign(Jbrake,J))/Ice::wheelI;
   double longForce=c.Cx*(wheelR*free-c.a)/(1.+step*wheelR*wheelR*c.Cx/Ice::wheelI);
   double latForce=-c.Cy*c.b;
   double magnitude=std::sqrt(longForce*longForce+latForce*latForce);
   if(magnitude>c.cap&&magnitude>0)longForce=c.cap*(longForce/magnitude);
   return (Ice::wheelI*free-step*wheelR*longForce)/Ice::wheelI;
 };
 for(int k=0;k<20000;k++){
   double a=.66+one(prng)*25,b=(one(prng)*2-1)*8,cap=one(prng)*5500;
   if(k%19==0)cap=0.;
   IceContact c{a,b,cap,7800./(1.+a*.12),9000./(1.+a*.20),(a+(one(prng)*2-1)*.25*std::max(.5,a))/wheelR};
   double d=c.allowance(0,700,step,false),dr=c.dragAllowance(700,step),br=c.allowance(-dr,700,step,true);
   assert(d>=0&&d<=700&&dr>=0&&dr<=700&&br>=0&&br<=700);checks+=6;
   most=std::max(most,std::abs(c.finalOmega(d,0,step)-independent(c,d,0)));
   most=std::max(most,std::abs(c.finalOmega(-dr,br,step)-independent(c,-dr,br)));
   double bound=.16*std::max(.5,a);
   if(d>0){assert(wheelR*independent(c,d,0)-a<=bound+1e-9);checks++;}
   if(dr>0){assert(wheelR*independent(c,-dr,0)-a>=-bound-1e-9);checks++;}
   if(br>0){assert(wheelR*independent(c,-dr,br)-a>=-bound-1e-9);checks++;}
   if(d>0&&d<699.99){assert(wheelR*independent(c,d+.001,0)-a>bound-1e-8);checks++;}
   if(br>0&&br<699.99){assert(wheelR*independent(c,-dr,br+.001)-a<-bound+1e-8);checks++;}
   tc+=d<699.99;abs+=br<699.99;drag+=dr<699.99;
   double prev=independent(c,0.,0.);
   for(int j=1;j<=10;j++){double v=independent(c,70.*j,0.);assert(v>=prev-1e-12);prev=v;checks++;}
 }
 assert(most<1e-10&&tc&&abs&&drag);
 std::cout<<"Independent contact envelope checks "<<checks<<" cases=20000 torque limited "<<tc<<" brake limited "<<abs<<" drag limited "<<drag<<" prediction max "<<most<<" rad/s\n";
 // Fictional long enclosed straight fixture: no street geometry, no claim
 // of real stopping distance. Same actual Boing+tyre+crank state solver.
 Course course;course.p={{0,0,0},{400,0,0},{800,0,0},{800,0,100},{800,0,300},{400,0,300},{0,0,300},{0,0,150}};
 for(size_t i=0;i<course.p.size();i++){course.s.push_back(course.length);course.length+=(course.p[(i+1)%course.p.size()]-course.p[i]).span();}
 auto flat=[](V){return Sample{0,31,true,1.};};
 for(int mode=0;mode<3;mode++){
  // 20 m/s rolling matched gear ratio under redline, equal grip scenarios.
  Vehicle v;v.setup(course,0);assert(v.configureGenericIce(true)&&v.initialise(flat));
  v.U=20;for(auto&w:v.omega)w=v.U/wheelR;v.ice.omega=Ice::ratio*v.U/wheelR;
  const double grip=mode==0?1.:mode==1?.3:.08;double minRpm=1e9,peakSlip=0;int stopped=-1;
  for(int i=0;i<240*25;i++){
   auto road=[&](V){return Sample{0,31,true,grip};};
   assert(v.advance({0,0,1,1},course,road));assert(v.off==0&&v.barrier==0&&v.rejected==0);
   assert(v.iceWheelResidual<1e-8&&v.maxEllipseExcess<1e-8&&v.singleForceResidual<1e-6);
   assert(v.assist.maxPredictionError<1e-9&&std::isfinite(v.assist.brakeHeat));
   minRpm=std::min(minRpm,v.ice.rpm());peakSlip=std::max(peakSlip,v.assist.maxHighSpeedSlip);
   if(v.speed()<.08){stopped=i+1;break;}
  }
  std::cout<<std::setprecision(12)<<"Synthetic 20m/s equal grip "<<grip<<" stop tick "<<stopped<<" distance "<<v.X<<" speed "<<v.speed()<<" rolling slip "<<peakSlip<<" rpmFloor "<<minRpm<<" ABS ticks "<<v.assist.absTicks<<" brakeHeat "<<v.assist.brakeHeat<<"\n";
  assert(stopped>0&&v.speed()<.08&&minRpm>740&&peakSlip<=.160001&&v.assist.absTicks>0);
 }
 // Zero friction from rest: allow crank/wheel work, but never mint body
 // propulsion. Abrupt dry-to-zero transitions are not claimed to preserve
 // target slip instantly; only intervention direction and energy are tested.
 {
  Vehicle v;v.setup(course,0);assert(v.configureGenericIce(true)&&v.initialise(flat));
  auto zero=[](V){return Sample{0,31,true,0.};};
  for(int i=0;i<720;i++){assert(v.advance({0,1,0,1},course,zero));assert(v.speed()==0&&v.X==0&&v.Z==0);for(int j=0;j<4;j++)assert(v.fxs[j]==0&&v.fys[j]==0);}
  assert(v.assist.tcTicks==720&&v.assist.maxPredictedSlip<=.160001);
  std::cout<<"Zero-friction launch: "<<v.ticks<<" ticks; exact zero body propulsion; max wheel slip "<<v.assist.maxPredictedSlip<<"\n";
 }
 {
  Vehicle v;v.setup(course,0);assert(v.configureGenericIce(true)&&v.initialise(flat));
  double speedBefore=0,peak=0;unsigned long long intervention=0;unsigned reduced=0;
  for(int i=0;i<1920;i++){
   auto road=[&](V){return Sample{0,31,true,i>=480&&i<960?.05:1.};};
   double pedal=i<1200?1.:0.;double brake=i>=1200?1.:0.;
   assert(v.advance({0,pedal,brake,1},course,road));assert(!v.barrier&&!v.off);
   if(i==479)speedBefore=v.speed();if(i>=480&&i<960){intervention+=v.assist.driveCap<699.999;reduced+=v.ice.drive[0]<=v.assist.driveCap+1e-8;}
   assert(v.iceWheelResidual<1e-8&&v.maxEllipseExcess<1e-8&&v.singleForceResidual<1e-6);
   assert(v.ice.drive[0]<=v.assist.driveCap+1e-8&&v.ice.drive[0]>=-v.assist.dragCap-1e-8);
   peak=std::max(peak,v.assist.maxHighSpeedSlip);
  }
  assert(speedBefore>0.5&&intervention>0&&reduced==480&&v.speed()<.08);
  std::cout<<"Abrupt low-grip patch: speed before "<<speedBefore<<" m/s, intervention "<<intervention<<" of480, limit obeyed480/480, peak rolling slip "<<peak<<", final speed "<<v.speed()<<"\n";
 }
}

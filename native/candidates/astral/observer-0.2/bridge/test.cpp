#include "astral-environment.hpp"
#include <iostream>
#include <stdexcept>
#include <iomanip>
using namespace astral_environment;
int main(){
size_t n=0; auto ck=[&](bool b){n++; if(!b)throw std::runtime_error("assertion "+std::to_string(n));};
auto dir=[](double elev,double az=0.){return ENU{std::cos(elev)*std::sin(az),std::cos(elev)*std::cos(az),std::sin(elev)};};
Geometry g{true,dir(pi/2),dir(pi/2),auKm,384400.,1.};
Weather w{};
auto e=evaluate(g,w);ck(e.valid);ck(std::abs(e.extraterrestrialNormalWm2-1361.)<1e-12);
ck(std::abs(e.sun.angularRadiusRad*180/pi-0.26645)<.0001);
ck(std::abs(e.moon.angularRadiusRad*180/pi-.25896)<.0001);
ck(std::abs(e.sun.diskVisibleFraction-1.)<1e-15);
ck(std::abs(visibleDisk(0.,1.)-.5)<1e-14);
ck(std::abs(visibleDisk(-.2,1.)+visibleDisk(.2,1.)-1.)<1e-14);
ck(std::abs(e.lunarLambertPhase-1.)<1e-14);
double lastPhase=-1.;
for(int i=0;i<=1000;i++){
  g.illuminatedFraction=i/1000.; auto a=evaluate(g,w);
  ck(a.valid);ck(a.lunarLambertPhase+1e-14>=lastPhase);lastPhase=a.lunarLambertPhase;
  if(i==0)ck(a.moon.directNormalLux<1e-16);
}
g.illuminatedFraction=.5;ck(std::abs(evaluate(g,w).lunarLambertPhase-1/pi)<1e-14);
g.illuminatedFraction=1.;
double lastTwilight=-1, maxResidual=0.;
for(int deg10=-900;deg10<=900;deg10++){
 g.sun=dir(deg10*pi/1800.,.71);g.moon=dir(deg10*pi/1800.,1.31);
 double prevDirect=1e9,prevMoon=1e9,prevT=1e9;
 for(double c:{0.,.1,1.,10.,100.}){
  w.cloudOpticalDepth=c;auto a=evaluate(g,w);ck(a.valid);
  ck(a.directNormalSolarWm2<=prevDirect+1e-10);
  ck(a.moon.directNormalLux<=prevMoon+1e-10);
  ck(a.sun.relativeTransmittance[0]<=prevT+1e-10);
  ck(a.sun.relativeTransmittance[0]>=a.sun.relativeTransmittance[1]);
  ck(a.sun.relativeTransmittance[1]>=a.sun.relativeTransmittance[2]);
  ck(a.globalHorizontalSolarWm2<=a.extraterrestrialNormalWm2*std::max(0.,g.sun.u)+1e-9);
  ck(a.globalHorizontalSolarWm2>=a.directHorizontalSolarWm2);
  ck(a.diffuseHorizontalSolarWm2>=0.);ck(a.sun.diskVisibleFraction>=0.&&a.sun.diskVisibleFraction<=1.);
  double v=a.globalHorizontalSolarWm2-a.directHorizontalSolarWm2-a.diffuseHorizontalSolarWm2;
  maxResidual=std::max(maxResidual,std::abs(v));ck(std::abs(v)<1e-10);
  if(deg10<=0){ck(a.globalHorizontalSolarWm2<=1e-10);}
  if(c==0.){ck(a.twilightEnvelope+1e-14>=lastTwilight);lastTwilight=a.twilightEnvelope;}
  prevDirect=a.directNormalSolarWm2;prevMoon=a.moon.directNormalLux;prevT=a.sun.relativeTransmittance[0];
 }
}
g.sun={1.,1.,1.};ck(!evaluate(g,w).valid);
g.sun=dir(0);g.sunDistanceKm=0;ck(!evaluate(g,w).valid);
g.sunDistanceKm=auKm;w.cloudOpticalDepth=-1;ck(!evaluate(g,w).valid);
w.cloudOpticalDepth=std::numeric_limits<double>::quiet_NaN();ck(!evaluate(g,w).valid);
w=Weather{};g.valid=false;ck(!evaluate(g,w).valid);
g.valid=true;g.sun=dir(pi/2);g.moon=dir(pi/2);
auto near=evaluate(g,w);g.moonDistanceKm=410000.;auto far=evaluate(g,w);
ck(near.moon.angularRadiusRad>far.moon.angularRadiusRad);
ck(near.moon.directNormalLux>far.moon.directNormalLux);
auto world=rugidWorldDirection({.3,.4,.5});ck(world.x==.3&&world.y==.5&&world.z==-.4);
std::cout<<std::setprecision(16)<<"assertions="<<n<<" max_horizontal_ledger_residual_Wm2="<<maxResidual<<"\n";
w=Weather{};g.moonDistanceKm=384400.;
for(double alt:{-20.,-12.,-6.,0.,10.,30.,60.,90.}){
 g.sun=dir(alt*pi/180.);g.moon=dir(pi/3);
 for(double cloud:{0.,1.,10.}){
 w.cloudOpticalDepth=cloud;auto a=evaluate(g,w);
 std::cout<<"alt="<<alt<<",cloud_OD="<<cloud<<",solar_DNI="<<a.directNormalSolarWm2<<",solar_GHI="<<a.globalHorizontalSolarWm2<<",twilight="<<a.twilightEnvelope<<",moon_lux="<<a.moon.directNormalLux<<"\n";
 }}
}

#include "astral_ephemeris.hpp"
#include <iostream>
#include <iomanip>
#include <sstream>
#include <chrono>
#include <cassert>
using namespace astral;
Vec3 ref(double az,double el){az*=radians;el*=radians;return{std::sin(az)*std::cos(el),std::cos(az)*std::cos(el),std::sin(el)};}
double ang(Vec3 a,Vec3 b){return 2*std::asin(std::min(1.,length(a-b)/2))/radians;}
int main(int argc,char**argv){
 const std::string path=argc>1?argv[1]:"astral-de441-2024-2032.bin";Ephemeris e;
 assert(e.load(path));assert(e.count()==11689);assert(e.startUtc()==1704067200&&e.endUtc()==1956528000);assert(e.residentBytes()<700000);
 auto a=observe(e,e.startUtc(),51.54,-.05),z=observe(e,e.endUtc(),51.54,-.05);assert(a.valid&&z.valid);
 assert(!observe(e,e.startUtc()-1,0,0).valid&&!observe(e,e.endUtc()+1,0,0).valid&&!observe(e,std::numeric_limits<double>::quiet_NaN(),0,0).valid&&!observe(e,e.startUtc(),91,0).valid&&!observe(e,e.startUtc(),0,-181).valid&&!observe(e,e.startUtc(),0,0,101000).valid);
 assert(observe(e,e.startUtc(),90,180).valid&&observe(e,e.endUtc(),-90,-180).valid);
 std::ifstream f(path,std::ios::binary);std::vector<uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});assert(bytes.size()==654624);
 bytes[500]^=0x10;assert(!e.fromBytes(bytes.data(),bytes.size()));assert(e.ready()&&e.count()==11689);assert(!e.fromBytes(bytes.data(),10));assert(!e.load("no-such-table"));assert(e.ready());
 std::ifstream q("topocentric-fixtures.csv");std::string l;int n=0;double maxSun=0,maxMoon=0,maxPhase=0,maxSunDist=0,maxMoonDist=0,sumSun=0,sumMoon=0,maxUnit=0;
 std::cout<<std::setprecision(12);
 while(std::getline(q,l)){
  std::replace(l.begin(),l.end(),',',' ');std::istringstream s(l);std::string site;double t,la,lo,h,sa,se,sd,ma,me,md,phase;s>>site>>t>>la>>lo>>h>>sa>>se>>sd>>ma>>me>>md>>phase;assert(s&&!s.fail());auto o=observe(e,t,la,lo,h);assert(o.valid);double es=ang(o.sun.enu,ref(sa,se)),em=ang(o.moon.enu,ref(ma,me)),ep=std::abs(o.lunarIlluminatedFraction-phase);
  maxSun=std::max(es,maxSun);maxMoon=std::max(em,maxMoon);maxPhase=std::max(ep,maxPhase);maxSunDist=std::max(maxSunDist,std::abs(o.sun.distanceKm-sd));maxMoonDist=std::max(maxMoonDist,std::abs(o.moon.distanceKm-md));
  maxUnit=std::max({maxUnit,std::abs(length(o.moon.enu)-1),std::abs(length(o.sun.enu)-1)});sumSun+=es;sumMoon+=em;++n;
  std::cout<<site<<' '<<t<<" sunErrDeg "<<es<<" moonErrDeg "<<em<<" phaseAbs "<<ep<<" sunKm "<<std::abs(o.sun.distanceKm-sd)<<" moonKm "<<std::abs(o.moon.distanceKm-md)<<"\n";
 }
 std::cout<<"fixtures "<<n<<" max_sun_deg "<<maxSun<<" max_moon_deg "<<maxMoon<<" mean_sun_deg "<<sumSun/n<<" mean_moon_deg "<<sumMoon/n<<" max_phase_fraction "<<maxPhase<<" max_sun_distance_km "<<maxSunDist<<" max_moon_distance_km "<<maxMoonDist<<" max_unit_error "<<maxUnit<<" resident_bytes "<<e.residentBytes()<<"\n";
 assert(n==144);assert(maxSun<.003&&maxMoon<.003&&maxPhase<.00002&&maxMoonDist<3&&maxSunDist<3&&maxUnit<1e-12);
 double maxJumpSun=0,maxJumpMoon=0;
 for(std::size_t i=1;i<e.count()-1;++i){
  double t=e.startUtc()+21600.*double(i);auto x=observe(e,t-.01,51.5458,-.0564),y=observe(e,t+.01,51.5458,-.0564);assert(x.valid&&y.valid);
  maxJumpSun=std::max(maxJumpSun,ang(x.sun.enu,y.sun.enu));maxJumpMoon=std::max(maxJumpMoon,ang(x.moon.enu,y.moon.enu));
 }
 std::cout<<"boundary_max_sun_deg_per_20ms "<<maxJumpSun<<" boundary_max_moon_deg_per_20ms "<<maxJumpMoon<<"\n";assert(maxJumpSun<.001&&maxJumpMoon<.001);
 auto begin=std::chrono::steady_clock::now();volatile double c=0;
 for(int i=0;i<1000000;i++){auto p=observe(e,e.startUtc()+10000.+i*250.,51.5458,-.0564,25);assert(p.valid);c=c+p.sun.enu.z+p.moon.enu.z+p.lunarIlluminatedFraction;}
 double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-begin).count();std::cout<<"one_million_queries_ms "<<ms<<" checksum "<<c<<"\nPASS\n";
}

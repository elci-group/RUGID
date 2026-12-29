#include "astral-star-erfa.hpp"
#include "astral-native.hpp"
#include "astral_ephemeris.hpp"
#include <iostream>
#include <iomanip>
int main(int argc,char**argv){
 if(argc!=3)return 64;
 astral_native::Catalogue cat;astral::Ephemeris eph;if(!cat.load(argv[1])||!eph.load(argv[2]))return 65;
 namespace a=astral_native;
 const double t=1798416000.,lat=51.5476,lon=-.0754;
 auto o=astral::observe(eph,t,lat,lon,22.);if(!o.valid)return 66;
 a::SkyState s;s.enabled=true;s.unixUtcSeconds=t;s.latitudeDeg=lat;s.longitudeDeg=lon;
 s.sun={{o.sun.enu.x,o.sun.enu.y,o.sun.enu.z},o.sun.angularRadiusRad};
 s.moon={{o.moon.enu.x,o.moon.enu.y,o.moon.enu.z},o.moon.angularRadiusRad};s.lunarIlluminatedFraction=o.lunarIlluminatedFraction;
 s.nightSkyMultiplier=1;s.aerosolOpticalDepth=.18;s.skyglowScale=10.;
 a::SkyState u=s;
 u.emitters.push_back({{10,8,4},6500,.72});u.emitters.push_back({{16,-7,3.6},6500,.72});
 a::Atmosphere dark(s,{}),urban(u,{});if(!dark.p.build(s,{})||!urban.p.build(u,{}))return 67;
 astral_erfa::Observer obs(t,lat,lon,22.);if(!obs.valid())return 68;
 std::cout<<std::setprecision(15);
 std::cout<<"id,e,n,u,mag,bv,dark_visibility,urban_visibility\n";
 for(const auto&st:cat.stars){
  astral_erfa::ENU enu; if(!obs.transform({st.ra,st.dec,st.pmra,st.pmdec,st.epoch},enu))return 69;
  a::Vec d{enu.e,enu.n,enu.u};if(d.z<=0)continue;
  double m=st.mag+dark.extinguish(d);
  std::cout<<st.id<<','<<d.x<<','<<d.y<<','<<d.z<<','<<m<<','<<st.bv<<','<<1-a::smooth(m,dark.limit(d)-.65,dark.limit(d)+.25)<<','<<1-a::smooth(m,urban.limit(d)-.65,urban.limit(d)+.25)<<'\n';
 }
 std::cerr<<std::setprecision(10)<<"moon "<<o.moon.enu.x<<" "<<o.moon.enu.y<<" "<<o.moon.enu.z<<" "<<o.lunarIlluminatedFraction<<"\n";
}

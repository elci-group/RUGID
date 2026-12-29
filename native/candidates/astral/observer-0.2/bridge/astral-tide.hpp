#pragma once
#include "astral_ephemeris.hpp"
namespace astral_environment {
// An equilibrium degree-2 forcing potential, NOT a water-height or current prediction.
// Caller hydrology must resolve coast geometry, friction, resonance, river flow and datum.
struct Tide {
 bool valid=false;
 double lunarM2s2=0,solarM2s2=0,combinedM2s2=0;
 double equivalentEquilibriumHeadM=0;
};
constexpr double nominalSunGM=1.3271244e20,moonGM=4.902800118e12;
constexpr double meanEarthRadiusM=6371008.8,g0=9.80665;
inline double p2(double c){return (3*c*c-1.)*.5;}
inline double degree2(double gm,double distanceM,double c,double radiusM=meanEarthRadiusM){
 return (gm*radiusM*radiusM)/(distanceM*distanceM*distanceM)*p2(std::clamp(c,-1.,1.));
}
inline Tide tide(const astral::Ephemeris& ep,double t,double lat,double lon,double dut1=0.) {
 Tide out;
 astral::Sample s;if(!std::isfinite(lat)||std::abs(lat)>90.||!std::isfinite(lon)||std::abs(lon)>180.||
    !std::isfinite(dut1)||std::abs(dut1)>1.||!ep.interpolate(t,s))return out;
 const double phi=lat*astral::radians, lst=astral::greenwichApparentSiderealRad(t,dut1)+lon*astral::radians;
 // Spherical Earth tide approximation; geodetic vs geocentric radius differences and Love numbers omitted.
 const astral::Vec3 zen{std::cos(phi)*std::cos(lst),std::cos(phi)*std::sin(lst),std::sin(phi)};
 const auto lunar=astral::unit(s.moonKm), solar=astral::unit(s.sunKm);
 out.lunarM2s2=degree2(moonGM,astral::length(s.moonKm)*1000.,astral::dot(zen,lunar));
 out.solarM2s2=degree2(nominalSunGM,astral::length(s.sunKm)*1000.,astral::dot(zen,solar));
 out.combinedM2s2=out.lunarM2s2+out.solarM2s2;
 out.equivalentEquilibriumHeadM=out.combinedM2s2/g0;
 out.valid=true;return out;
}
}

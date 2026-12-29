#pragma once
#include <algorithm>
#include <cmath>
#include <array>
#include <cstdint>
#include <limits>
// ASTRAL boundary contract. Position is astronomy-owned; weather and material transport
// are consumer-owned. No screen exposure or tone mapping is mixed into solar energy.
namespace astral_environment {
constexpr double pi=3.1415926535897932384626433832795;
constexpr double auKm=149597870.7, sunRadiusKm=695700., moonRadiusKm=1737.4;
using RGB=std::array<double,3>;
struct ENU { double e=0,n=0,u=0; };
inline double dot(ENU a,ENU b){return a.e*b.e+a.n*b.n+a.u*b.u;}
inline bool finite(ENU v){return std::isfinite(v.e)&&std::isfinite(v.n)&&std::isfinite(v.u);}
inline ENU unit(ENU v){double n=std::sqrt(dot(v,v));return {v.e/n,v.n/n,v.u/n};}
inline bool direction(ENU v){double n=dot(v,v);return finite(v)&&std::isfinite(n)&&std::abs(n-1)<1e-5;}
inline double sat(double v){return std::max(0.,std::min(v,1.));}
inline double smooth(double a,double b,double x){double t=sat((x-a)/(b-a));return t*t*(3-2*t);}
struct Geometry {
    bool valid=false; ENU sun,moon;
    double sunDistanceKm=0,moonDistanceKm=0,illuminatedFraction=0;
};
struct Weather {
    // Vertical optical depths at nominal RGB wavelengths;
    // set by Nimbus or a test fixture, not fetched ambient conditions.
    RGB extinction{.14,.20,.34};
    double broadbandOpticalDepth=.20;
    double cloudOpticalDepth=0.; // horizontally homogeneous approximation
    double pressureRatio=1.;
    double cloudForwardScatterFraction=.70; // exploratory diffuse redistribution coefficient
};
struct Source {
    ENU enu{}; double altitudeRad=0,angularRadiusRad=0,diskVisibleFraction=0;
    RGB relativeTransmittance{};
    double directNormalLux=0;
};
struct Environment {
    bool valid=false;
    Source sun,moon;
    double extraterrestrialNormalWm2=0;
    double directNormalSolarWm2=0, directHorizontalSolarWm2=0,
           diffuseHorizontalSolarWm2=0, globalHorizontalSolarWm2=0;
    double twilightEnvelope=0, lunarLambertPhase=0;
};
inline bool in(double x,double a,double b){return std::isfinite(x)&&x>=a&&x<=b;}
inline bool valid(const Geometry& g,const Weather& w){
    if(!g.valid||!direction(g.sun)||!direction(g.moon)||
       !in(g.sunDistanceKm,1.4e8,1.6e8)||!in(g.moonDistanceKm,340000.,420000.)||
       !in(g.illuminatedFraction,0.,1.)||!in(w.broadbandOpticalDepth,0.,5.)||
       !in(w.cloudOpticalDepth,0.,150.)||!in(w.pressureRatio,.2,1.2)||
       !in(w.cloudForwardScatterFraction,0.,1.))return false;
    for(auto a:w.extinction)if(!in(a,0.,5.))return false;
    return true;
}
// Kasten-Young relative optical air mass. Geometric elevation is used here as
// approximation; near-horizon refraction and altitude-specific atmosphere HOLD.
inline double airMass(double altitudeRad){
    const double z=90.-std::max(0.,altitudeRad)*180./pi;
    return 1./(std::cos(z*pi/180.)+.50572*std::pow(96.07995-z,-1.6364));
}
// Exact circular segment fraction in the tangent image plane, no refraction.
inline double visibleDisk(double altitudeRad,double radiusRad){
    const double t=altitudeRad/radiusRad;
    if(t<=-1)return 0.;
    if(t>=1)return 1.;
    return (std::acos(-t)+t*std::sqrt(1.-t*t))/pi;
}
inline Source makeSource(ENU dir,double distance,double bodyRadius,const Weather& w){
    Source s; s.enu=unit(dir);s.altitudeRad=std::asin(std::clamp(s.enu.u,-1.,1.));
    s.angularRadiusRad=std::asin(bodyRadius/distance);
    s.diskVisibleFraction=visibleDisk(s.altitudeRad,s.angularRadiusRad);
    const double m=airMass(s.altitudeRad);
    for(unsigned i=0;i<3;i++)s.relativeTransmittance[i]=s.diskVisibleFraction*std::exp(-m*(w.extinction[i]*w.pressureRatio+w.cloudOpticalDepth));
    return s;
}
inline Environment evaluate(const Geometry& g,const Weather& w={}){
    Environment out;if(!valid(g,w))return out;
    out.sun=makeSource(g.sun,g.sunDistanceKm,sunRadiusKm,w);
    out.moon=makeSource(g.moon,g.moonDistanceKm,moonRadiusKm,w);
    const double distanceScale=std::pow(auKm/g.sunDistanceKm,2.);
    const double lunarScale=std::pow(384400./g.moonDistanceKm,2.);
    out.extraterrestrialNormalWm2=1361.*distanceScale;
    const double s=std::max(0.,out.sun.enu.u);
    const double m=airMass(out.sun.altitudeRad);
    const double a=std::exp(-m*w.broadbandOpticalDepth*w.pressureRatio);
    const double c=std::exp(-m*w.cloudOpticalDepth);
    // Normal direct beam converted to horizontal by projection. Sun below horizon
    // gives zero surface energy; the display disk's geometric limb can still be visible.
    const double incident=out.extraterrestrialNormalWm2*s;
    out.directNormalSolarWm2=s>0.?out.extraterrestrialNormalWm2*a*c*out.sun.diskVisibleFraction:0.;
    out.directHorizontalSolarWm2=out.directNormalSolarWm2*s;
    // Proxy split of otherwise attenuated horizontal energy. Conservative, no
    // double counting; not a validated local clear-sky radiative transfer prediction.
    const double lost=std::max(0.,incident-out.directHorizontalSolarWm2);
    out.diffuseHorizontalSolarWm2=lost*w.cloudForwardScatterFraction;
    out.globalHorizontalSolarWm2=out.directHorizontalSolarWm2+out.diffuseHorizontalSolarWm2;
    // Approximate photometric conversion, independent of RGB display exposure.
    out.sun.directNormalLux=out.directNormalSolarWm2*93.;
    const double phase=std::acos(std::clamp(2*g.illuminatedFraction-1.,-1.,1.));
    out.lunarLambertPhase=std::max(0.,(std::sin(phase)+(pi-phase)*std::cos(phase))/pi);
    out.moon.directNormalLux=.25*lunarScale*out.lunarLambertPhase*
           std::exp(-airMass(out.moon.altitudeRad)*(w.broadbandOpticalDepth*w.pressureRatio+w.cloudOpticalDepth))*
           out.moon.diskVisibleFraction;
    // Display twilight control only; conventional USNO astronomical twilight cutoff.
    // Value at -18deg is zero and value at +6deg is one, without hard discontinuities.
    out.twilightEnvelope=smooth(-18.,6.,out.sun.altitudeRad*180./pi);
    out.valid=true;return out;
}
struct WorldXYZ {double x,y,z;};
inline WorldXYZ rugidWorldDirection(ENU v){return {v.e,v.u,-v.n};} // x east, y up, z south
}

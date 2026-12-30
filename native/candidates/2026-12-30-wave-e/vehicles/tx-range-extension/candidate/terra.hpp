#pragma once
namespace terra_boing {
#include "boing.h"
}
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace terra {
using terra_boing::Setup;
constexpr double g=9.80665,pi=3.141592653589793;
struct Occupant {double kg; double longitudinal_m; double left_m; double height_m;}; // position relative to unladen sprung CG in x/z, height above road
struct Loaded {Setup setup; double totalKg, lateralCG, longitudinalCG_shift; double wheelNormalN[4];};
inline bool finite(double x){return std::isfinite(x);}
inline Loaded load(const Setup& base,Occupant d){
 if(!finite(d.kg)||!finite(d.longitudinal_m)||!finite(d.left_m)||!finite(d.height_m)||d.kg<0||d.kg>500||d.height_m<0||d.height_m>3||!finite(base.mass)||base.mass<=0||base.front<=0||base.rear<=0||base.track[0]<=0||base.track[1]<=0||d.longitudinal_m>base.front+.25||d.longitudinal_m< -base.rear-.25||std::abs(d.left_m)>std::min(base.track[0],base.track[1])*.5)throw std::invalid_argument("invalid load coordinates or mass");
 Loaded a{};a.setup=base;auto &s=a.setup;
 a.longitudinalCG_shift=d.kg*d.longitudinal_m/(s.mass+d.kg);
 a.lateralCG=d.kg*d.left_m/(s.mass+d.kg);
 s.mass+=d.kg;s.front-=a.longitudinalCG_shift;s.rear+=a.longitudinalCG_shift;
 const double dz=d.height_m-base.height;
 s.height=(base.mass*base.height+d.kg*d.height_m)/s.mass;
 const double reduced=base.mass*d.kg/s.mass;
 s.pitch_inertia+=reduced*(d.longitudinal_m*d.longitudinal_m+dz*dz);
 s.roll_inertia+=reduced*(d.left_m*d.left_m+dz*dz);
 a.totalKg=s.mass;
 for(int i=0;i<4;i++){a.totalKg+=s.wheel[i].mass;const double share=(i<2?s.rear:s.front)/(s.front+s.rear);const double left=.5+a.lateralCG/s.track[i/2];a.wheelNormalN[i]=g*(s.mass*share*(i%2?1-left:left)+s.wheel[i].mass);}
 return a;
}
struct Drive {double torqueNm,powerW,ratio,eff,radiusM,Cda,Crr,mu,driveShare;};
struct Gross {double torqueForceN,powerForceN,gripForceN,roadLoadN,accelMps2,brakeMps2,stopDistanceM,cornerG;};
inline Gross envelope(const Loaded& a,const Drive& p,double speed,double airDensity=1.225){
 for(double k:{p.torqueNm,p.powerW,p.ratio,p.eff,p.radiusM,p.Cda,p.Crr,p.mu,p.driveShare,speed,airDensity})if(!finite(k))throw std::invalid_argument("non-finite");
 if(p.torqueNm<0||p.powerW<0||p.ratio<=0||p.eff<=0||p.eff>1||p.radiusM<=0||p.Cda<0||p.Crr<0||p.mu<=0||p.mu>2||p.driveShare<=0||p.driveShare>1||speed<0||airDensity<=0)throw std::invalid_argument("invalid drivetrain or road parameter");
 Gross r{};r.torqueForceN=p.torqueNm*p.ratio*p.eff/p.radiusM;r.powerForceN=speed>0.1?p.powerW*p.eff/speed:1e30;
 // Approximate drive axle normal share at static; dynamic weight transfer remains Boing coupled.
 r.gripForceN=a.totalKg*g*p.mu*p.driveShare;r.roadLoadN=a.totalKg*g*p.Crr+.5*airDensity*p.Cda*speed*speed;
 r.accelMps2=(std::min({r.torqueForceN,r.powerForceN,r.gripForceN})-r.roadLoadN)/a.totalKg;
 r.brakeMps2=p.mu*g;r.stopDistanceM=speed*speed/(2*r.brakeMps2);r.cornerG=p.mu;return r;
}
inline double wheelRate(double sprungCornerKg,double hz){if(!finite(sprungCornerKg)||!finite(hz)||sprungCornerKg<=0||hz<=0)throw std::invalid_argument("invalid ride target");return sprungCornerKg*std::pow(2*pi*hz,2);}
inline double damping(double m,double k,double zeta){if(!finite(m)||!finite(k)||!finite(zeta)||m<=0||k<=0||zeta<0||zeta>2)throw std::invalid_argument("invalid damping target");return 2*zeta*std::sqrt(m*k);}
}
// Native separate loaded step; legacy Original boing_step unchanged.
int boing_step_loaded(const terra::Loaded*,terra_boing::State*,const terra_boing::Input*,const terra_boing::Input*,double,terra_boing::Output*);

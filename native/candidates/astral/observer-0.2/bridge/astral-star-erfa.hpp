#pragma once
#include <erfa.h>
#include <cmath>
#include <algorithm>
#include <array>
namespace astral_erfa {
constexpr double pi=3.1415926535897932384626433832795,rad=pi/180.,mas=rad/3600000.;
struct Position {double ra,dec,pmra,pmdec,epoch;}; // radians; mas/yr, mu-alpha*cos(dec); Julian year
struct ENU {double e,n,u;};
inline std::array<double,2> propagatedICRS(const Position& p,double mjd){
    double year=2000.+(mjd-51544.5)/365.25,k=(year-p.epoch)*mas;
    const double cr=std::cos(p.ra),sr=std::sin(p.ra),cd=std::cos(p.dec),sd=std::sin(p.dec);
    double x=cd*cr-k*(sr*p.pmra+sd*cr*p.pmdec),
           y=cd*sr+k*(cr*p.pmra-sd*sr*p.pmdec),
           z=sd+k*cd*p.pmdec;
    return {eraAnp(std::atan2(y,x)),std::atan2(z,std::hypot(x,y))};
}
class Observer{
    eraASTROM astrom_{};
    double mjd_=0.;
    bool ready_=false;int status_=-1;
public:
    explicit Observer(double unixUtc,double latDeg,double lonDeg,double altitudeM=0.,double dut1=0.,double xpArcsec=0.,double ypArcsec=0.){
        if(!std::isfinite(unixUtc)||!std::isfinite(latDeg)||std::abs(latDeg)>90.||!std::isfinite(lonDeg)||std::abs(lonDeg)>180.||
           !std::isfinite(altitudeM)||altitudeM<-500.||altitudeM>100000.||!std::isfinite(dut1)||std::abs(dut1)>1.||
           !std::isfinite(xpArcsec)||!std::isfinite(ypArcsec)||std::abs(xpArcsec)>2.||std::abs(ypArcsec)>2.)return;
        mjd_=40587.+unixUtc/86400.;double eo=0.;
        status_=eraApco13(2400000.5,mjd_,dut1,lonDeg*rad,latDeg*rad,altitudeM,
             xpArcsec*rad/3600.,ypArcsec*rad/3600.,0.,10.,.0,.55,&astrom_,&eo);
        ready_=status_>=0;
    }
    bool valid()const{return ready_;}int status()const{return status_;}
    bool transform(const Position& p,ENU& out){
        if(!ready_||!std::isfinite(p.ra)||p.ra<0.||p.ra>=2*pi||!std::isfinite(p.dec)||std::abs(p.dec)>pi/2||
           !std::isfinite(p.pmra)||!std::isfinite(p.pmdec)||!std::isfinite(p.epoch))return false;
        auto v=propagatedICRS(p,mjd_);
        double ri,di,az,zd,ha,dec,ra;eraAtciqz(v[0],v[1],&astrom_,&ri,&di);eraAtioq(ri,di,&astrom_,&az,&zd,&ha,&dec,&ra);
        out={std::sin(zd)*std::sin(az),std::sin(zd)*std::cos(az),std::cos(zd)};
        return std::isfinite(out.e)&&std::isfinite(out.n)&&std::isfinite(out.u);
    }
};
}

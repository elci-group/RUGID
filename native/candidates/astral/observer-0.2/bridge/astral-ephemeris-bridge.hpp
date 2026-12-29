#pragma once
#include "astral-environment.hpp"
#include "astral_ephemeris.hpp"
namespace astral_environment {
inline Geometry geometry(const astral::Observation& o) {
    return {o.valid,{o.sun.enu.x,o.sun.enu.y,o.sun.enu.z},{o.moon.enu.x,o.moon.enu.y,o.moon.enu.z},
       o.sun.distanceKm,o.moon.distanceKm,o.lunarIlluminatedFraction};
}
inline Environment evaluateAt(const astral::Ephemeris& ep, double utc,
        double lat,double lon,double altitudeM,const Weather& w={},double dut1Seconds=0) {
    return evaluate(geometry(astral::observe(ep,utc,lat,lon,altitudeM,dut1Seconds)),w);
}
}

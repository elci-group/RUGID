#include "astral-ephemeris-bridge.hpp"
#include <iostream>
#include <iomanip>
#include <stdexcept>
#include <cstdint>
using namespace astral_environment;
int main(int argc,char**argv){
 if(argc!=2)return 64;
 astral::Ephemeris e;if(!e.load(argv[1]))return 65;
 uint64_t checks=0,hours=0;double maxAng=0.,maxBudget=0.,monthlyMax=0.,monthlyMin=1.,sumW=0,cloudW=0;int night=0,day=0;
 auto ck=[&](bool x){checks++;if(!x)throw std::runtime_error("failed check "+std::to_string(checks));};
 for(double t=e.startUtc();t<=e.endUtc();t+=3600.){
  // Hackney public geographic origin + four planet-wide latitude / longitude test controls.
  for(auto ll:{std::array<double,2>{51.545,-.055}, {0.,0.},{-33.86,151.20},{66.55,25.85}}){
   auto o=astral::observe(e,t,ll[0],ll[1],30.);auto clear=evaluate(geometry(o));Weather w;w.cloudOpticalDepth=2.;auto cloudy=evaluateAt(e,t,ll[0],ll[1],30.,w);
   ck(o.valid&&clear.valid&&cloudy.valid);hours++;
   maxAng=std::max(maxAng,std::max(std::abs(clear.sun.angularRadiusRad-o.sun.angularRadiusRad),std::abs(clear.moon.angularRadiusRad-o.moon.angularRadiusRad)));
   auto d=clear.sun.enu;ck(std::abs(d.e-o.sun.enu.x)<1e-12&&std::abs(d.n-o.sun.enu.y)<1e-12&&std::abs(d.u-o.sun.enu.z)<1e-12);
   ck(std::abs(clear.moon.enu.u-o.moon.enu.z)<1e-12);
   ck(clear.globalHorizontalSolarWm2+1e-9>=cloudy.globalHorizontalSolarWm2);
   ck(clear.moon.directNormalLux+1e-9>=cloudy.moon.directNormalLux);
   double bound=clear.extraterrestrialNormalWm2*std::max(0.,d.u);double err=std::max(0.,clear.globalHorizontalSolarWm2-bound);maxBudget=std::max(maxBudget,err);ck(err<1e-9);
   if(d.u<=0.){ck(clear.globalHorizontalSolarWm2<=1e-12);night++;}else day++;
   if(ll[0]==51.545){sumW+=clear.globalHorizontalSolarWm2;cloudW+=cloudy.globalHorizontalSolarWm2;monthlyMin=std::min(monthlyMin,o.lunarIlluminatedFraction);monthlyMax=std::max(monthlyMax,o.lunarIlluminatedFraction);}
  }
 }
 ck(!evaluateAt(e,e.startUtc()-1.,51.545,-.055,30.).valid);
 ck(!evaluateAt(e,e.endUtc()+1.,51.545,-.055,30.).valid);
 ck(maxAng<1e-14);ck(monthlyMin<.001&&monthlyMax>.999);
 std::cout<<std::setprecision(15)<<"hour_site_samples="<<hours<<" assertions="<<checks<<" day_samples="<<day<<" night_samples="<<night<<" max_angular_radius_difference_rad="<<maxAng<<" max_solar_budget_excess_Wm2="<<maxBudget<<" phase_min="<<monthlyMin<<" phase_max="<<monthlyMax<<" clear_hackney_Wh_sum="<<sumW<<" cloudy_hackney_Wh_sum="<<cloudW<<"\n";
}

#include "astral-tide.hpp"
#include <iostream>
#include <iomanip>
#include <stdexcept>
using namespace astral_environment;
int main(int argc,char**argv){
 if(argc!=2)return 64;
 astral::Ephemeris e;if(!e.load(argv[1]))return 65;
 unsigned n=0;auto ck=[&](bool b){++n;if(!b)throw std::runtime_error("check "+std::to_string(n));};
 ck(std::abs(degree2(1.,1.,1.,1.)-1.)<1e-16);ck(std::abs(degree2(1.,1.,0.,1.)+.5)<1e-16);
 ck(std::abs(degree2(1.,2.,1.,1.)-.125)<1e-16);
 double sum=0.;for(int i=0;i<10000;i++){double u=-1.+(i+.5)*2/10000.;sum+=p2(u)/10000.;}
 ck(std::abs(sum)<1e-8);
 double lo=10.,hi=-10.,maxResidual=0.;int changes=0,last=0;unsigned steps=0;
 for(double t=e.startUtc();t<=e.endUtc();t+=3600.){
  auto a=tide(e,t,51.545,-.055);auto b=tide(e,t,-51.545,179.945);ck(a.valid&&b.valid);
  ck(std::abs(a.combinedM2s2-b.combinedM2s2)<1e-12);
  maxResidual=std::max(maxResidual,std::abs(a.combinedM2s2-a.lunarM2s2-a.solarM2s2));
  ck(a.equivalentEquilibriumHeadM>-.5&&a.equivalentEquilibriumHeadM<1.);
  lo=std::min(lo,a.equivalentEquilibriumHeadM);hi=std::max(hi,a.equivalentEquilibriumHeadM);
  int sign=a.equivalentEquilibriumHeadM>0?1:-1;if(last&&sign!=last)changes++;last=sign;steps++;
 }
 ck(!tide(e,e.startUtc()-1,51.545,-.055).valid);
 ck(!tide(e,e.startUtc(),91.,-.055).valid);
 std::cout<<std::setprecision(15)<<"hourly_hackney_potential_samples="<<steps<<" assertions="<<n<<" global_spherical_mean_P2="<<sum<<" max_additive_residual_m2_s2="<<maxResidual<<" equilibrium_head_min_m="<<lo<<" equilibrium_head_max_m="<<hi<<" zero_crossings="<<changes<<" (forcing only, not real tide predictions)\n";
}

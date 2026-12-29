#include "astral-star-erfa.hpp"
#include "astral-native.hpp"
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <chrono>
int main(int argc,char**argv){
 if(argc!=2)return 64;
 astral_native::Catalogue cat;if(!cat.load(argv[1]))return 65;
 size_t n=0,cmp=0,priorHorizonDivergence=0,warns=0;double maxNorm=0.,maxExact=0.,maxPrior=0.,squared=0.;
 auto ck=[&](bool b){++n;if(!b)throw std::runtime_error("check "+std::to_string(n));};
 auto angle=[](astral_native::Vec a,astral_native::Vec b){return std::atan2(astral_native::norm(astral_native::cross(a,b)),astral_native::dot(a,b))/astral_erfa::rad*3600.;};
 auto begin=std::chrono::steady_clock::now();
 for(double utc:{1704067200.,1798459200.,1872374400.,1956528000.}){
  for(auto ll:{std::array<double,2>{51.545,-.055},{0.,0.},{-33.86,151.20},{66.55,25.85}}){
   astral_erfa::Observer ob(utc,ll[0],ll[1],30.);
   ck(ob.valid());warns+=ob.status()>0;astral_native::Observer old(utc,ll[0],ll[1]);
   for(auto& st:cat.stars){
    astral_erfa::Position p{st.ra,st.dec,st.pmra,st.pmdec,st.epoch};astral_erfa::ENU q{};
    ck(ob.transform(p,q));astral_native::Vec a{q.e,q.n,q.u};auto b=old.transform(st);
    maxNorm=std::max(maxNorm,std::abs(astral_native::norm(a)-1.));
    ck(std::abs(astral_native::norm(a)-1.)<1e-12);
    double err=angle(a,b);maxPrior=std::max(maxPrior,err);squared+=err*err;cmp++;if((a.z>0)!=(b.z>0))priorHorizonDivergence++;
    // Public all-in-one ERFA entrypoint as reference to cached split calculation, sampled 1/128 stars.
    if(st.id%128==0){
     auto v=astral_erfa::propagatedICRS(p,40587.+utc/86400.);
     double az,zd,ha,dec,ra,eo;
     int status=eraAtco13(v[0],v[1],0.,0.,0.,0.,2400000.5,40587.+utc/86400.,0.,ll[1]*astral_erfa::rad,ll[0]*astral_erfa::rad,30.,0.,0.,0.,10.,0.,.55,&az,&zd,&ha,&dec,&ra,&eo);
     ck(status>=0);astral_native::Vec ref{std::sin(zd)*std::sin(az),std::sin(zd)*std::cos(az),std::cos(zd)};
     double e=angle(a,ref);maxExact=std::max(maxExact,e);ck(e<1e-5);
    }
   }
  }
 }
 const auto sec=std::chrono::duration<double>(std::chrono::steady_clock::now()-begin).count();
 std::cout<<std::setprecision(15)<<"stars="<<cat.stars.size()<<" positions="<<cmp<<" assertions="<<n<<" max_unit_norm_error="<<maxNorm<<" max_cached_vs_all_in_one_arcsec="<<maxExact<<" prior_mean_of_date_RMS_difference_arcsec="<<std::sqrt(squared/cmp)<<" max_prior_difference_arcsec="<<maxPrior<<" prior_horizon_disagreements="<<priorHorizonDivergence<<" observer_dubious_year_warnings="<<warns<<"\n";
 std::cerr<<"host_suite_seconds="<<sec<<"\n";
}

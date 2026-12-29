#pragma once
#include "astral-star-erfa.hpp"
#include "classifier.hpp"
namespace astral_erfa {
struct Region { std::string code;bool stableAtOneArcmin=false; };
class MeanB1875 {
 double matrix_[3][3]{};
public:
 MeanB1875(){
    double d0,d1;eraEpb2jd(1875.,&d0,&d1);eraPmat06(d0,d1,matrix_);
 }
 Region classify(const astral_catalogue::Constellations& catalogue,double icrsRa,double icrsDec) {
    // IAU 2006 bias/precession at Besselian epoch B1875: mean equator/equinox
    // rather than exact historical FK4 realization. Flag close-to-boundary rows
    // conservatively; classification near a boundary remains HOLD.
    if(!std::isfinite(icrsRa)||!std::isfinite(icrsDec)||std::abs(icrsDec)>pi/2)return {};
    double p[3],b[3];eraS2c(icrsRa,icrsDec,p);eraRxp(matrix_,p,b);double ra,dec;eraC2s(b,&ra,&dec);
    auto label=[&](double r,double d){return catalogue.classify(eraAnp(r)*12/pi,d/rad);};
    Region out{label(ra,dec),true};if(out.code.empty())return {};
    constexpr double delta=rad/60.;
    for(int i=0;i<16;i++){
       double theta=i*2*pi/16.;
       double q[3],a[3]={-std::sin(ra),std::cos(ra),0.},t[3]={-std::sin(dec)*std::cos(ra),-std::sin(dec)*std::sin(ra),std::cos(dec)};
       for(int j=0;j<3;j++)q[j]=std::cos(delta)*b[j]+std::sin(delta)*(a[j]*std::cos(theta)+t[j]*std::sin(theta));
       double rr,dd;eraC2s(q,&rr,&dd);if(label(rr,dd)!=out.code)out.stableAtOneArcmin=false;
    }
    return out;
 }
};
}

#include "luminar-view.hpp"
#include <cassert>
#include <cmath>
#include <iostream>
#include <iomanip>
using namespace luminar_unified;
struct V{float x,y,z;};
#include "unified-room.hpp"
// Independent rectangular plane intersection, not the native two-triangle routine.
double rect(Dir p,Dir u,Dir v,Dir o,Dir d){
 Dir n=cross(u,v);double den=d.dot(n);if(std::abs(den)<1e-11)return 1e30;
 double t=(p-o).dot(n)/den;if(t<=1e-7)return 1e30;
 Dir r=o+d*t-p;double a=r.dot(u)/u.dot(u),b=r.dot(v)/v.dot(v);
 return a>=-1e-10&&a<=1.+1e-10&&b>=-1e-10&&b<=1.+1e-10?t:1e30;
}
int main(){
 Room r;Config c;c.sidedIncident=true;c.sparseIncident=true;c.depth=0;c.diffuseSamples=0;c.apertureHalfAngle=.48;c.angularSamples=16;Field f;assert(f.bake(r.panels,r.beams,c,10));
 luminar_view::SkyIncident sky(f,10,8,8,4000000);
 constexpr unsigned M=64,A=128;double mae=0,mse=0,maxerr=0,maxSupport=0;uint64_t nodes=0,paths=0;
 for(unsigned i=0;i<r.panels.size();i++){
  auto&p=r.panels[i];if(p.medium)continue;unsigned N=p.grid;
  for(unsigned s=0;s<2;s++)for(unsigned x:{N/4,N/2,3*N/4})for(unsigned y:{N/4,N/2,3*N/4}){
   Dir n=p.normal()*(s?-1.:1.),o=p.p+p.u*(double(x)/N)+p.v*(double(y)/N)+n*1e-6,U,V;unit(cross(n,std::abs(n.z)<.8?Dir{0,0,1}:Dir{1,0,0}),U);V=cross(n,U);
   luminar_view::SkyBasis result;
   for(unsigned j=0;j<M;j++){double mu=(j+.5)/M,rad=std::sqrt(1-mu*mu),weight=2*mu/(M*A);
    for(unsigned k=0;k<A;k++){double phi=2*luminar_view::skyPi*(k+.38196601125*j)/A;Dir d=n*mu+(U*std::cos(phi)+V*std::sin(phi))*rad;
     ++paths;bool blocked=false;
     for(const auto&q:r.panels)if(rect(q.p,q.u,q.v,o,d)<1e30){blocked=true;break;}
     if(blocked)continue;
     for(const auto&b:r.beams){Dir axis;unit(b.d,axis);if((d*(-1.)).dot(axis)>=std::cos(.48)&&rect(b.p,b.u,b.v,o,d)<1e30){blocked=true;break;}}
     if(blocked)continue;double q=std::abs(d.y);result.horizon+=(1-q)*weight;if(d.y>=0)result.zenith+=q*weight;else result.ground+=q*weight;
    }
   }
   auto a=sky.at(i,x,y,s);for(double err:{a.horizon-result.horizon,a.zenith-result.zenith,a.ground-result.ground}){mae+=std::abs(err);mse+=err*err;maxerr=std::max(maxerr,std::abs(err));}
   maxSupport=std::max(maxSupport,std::abs(a.support()-result.support()));++nodes;
  }
 }
 assert(nodes==144&&paths==1179648);mae/=3*nodes;mse/=3*nodes;
 assert(mae<.025&&maxerr<.15&&maxSupport<.2);
 std::cout<<std::setprecision(10)<<"independent_native_reference_nodes "<<nodes<<" reference_rays "<<paths<<" mean_abs_basis_error "<<mae<<" rms_basis_error "<<std::sqrt(mse)<<" max_abs_basis_error "<<maxerr<<" max_support_error "<<maxSupport<<"\n";
}

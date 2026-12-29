#pragma once
// DLT0.9 direct environment-to-diffuse support. Geometry-only transfer of
// boundary basis radiances, using the same hemisphere and virtual apertures
// as the camera, separate from finite source coefficients. No diffuse bounce
// or penetration through any geometry in this first explicit opt-in path.
#include "luminar-unified.hpp"
namespace luminar_view {
using namespace luminar_unified;
inline constexpr double skyPi=3.14159265358979323846;
inline RGB skyBoundary(Dir d,RGB horizon,RGB zenith,RGB ground){
 double q=std::clamp(std::abs(d.y),0.,1.);return horizon*(1-q)+(d.y>=0?zenith:ground)*q;
}
struct SkyStats{uint64_t rays=0,geometryBlocked=0,apertureBlocked=0,escaped=0,nodes=0;};
struct SkyBasis{double horizon=0,zenith=0,ground=0;
 RGB eval(RGB h,RGB z,RGB g)const{return h*horizon+z*zenith+g*ground;}
 double support()const{return horizon+zenith+ground;}
};
class SkyIncident {
 std::vector<Panel> p_;std::vector<Beam> beams_;std::vector<size_t> offsets_;
 std::vector<SkyBasis> nodes_;
 uint64_t generation_;unsigned radial_,azimuth_;double cone_;
 SkyStats stats_;
 static bool eq(Dir a,Dir b){return a.x==b.x&&a.y==b.y&&a.z==b.z;}
 static bool beamEq(const Beam&a,const Beam&b){return eq(a.p,b.p)&&eq(a.u,b.u)&&eq(a.v,b.v)&&eq(a.d,b.d);}
 static bool panelEq(const Panel&a,const Panel&b){return eq(a.p,b.p)&&eq(a.u,b.u)&&eq(a.v,b.v)&&a.grid==b.grid&&a.medium==b.medium;}
 struct Aperture{Dir p,u,v,axis;};std::vector<Aperture> apertures_;
 bool masks(Dir o,Dir d,double limit)const{
  for(const auto&a:apertures_){if((d*(-1.)).dot(a.axis)<std::cos(cone_))continue;double t,u,v;
   if((triHit(o,d,a.p,a.p+a.u,a.p+a.u+a.v,t,u,v)&&t<limit-1e-7)||
     (triHit(o,d,a.p,a.p+a.u+a.v,a.p+a.v,t,u,v)&&t<limit-1e-7))return true;
  }return false;
 }
public:
 // R radial bins in disk radius squared and A uniform azimuth bins.
 // Equal projected solid angle; each comparison is independent of RGB cues.
 SkyIncident(const Field&f,uint64_t gen,unsigned R,unsigned A,uint64_t maxRays):
 p_(f.viewPanels(gen)),beams_(f.viewBeams(gen)),generation_(gen),radial_(R),azimuth_(A),cone_(f.sourceCone(gen)){
  if(!f.sidedIncident(gen)||R<1||R>64||A<4||A>128||A%4||maxRays<1||maxRays>16000000)throw std::invalid_argument("sky incident config");
  offsets_.push_back(0);for(const auto& p:p_)offsets_.push_back(offsets_.back()+2*size_t(p.grid+1)*(p.grid+1));
  if(offsets_.back()>maxRays/(uint64_t(R)*A))throw std::runtime_error("sky incident ray budget");
  for(const auto& b:beams_)if(cone_>0){Dir d;unit(b.d,d);apertures_.push_back({b.p,b.u,b.v,d});}
  nodes_.resize(offsets_.back());const double w=1./(R*A);
  for(unsigned i=0;i<p_.size();i++){const auto&p=p_[i];unsigned N=p.grid;const Dir normal=p.normal();
   for(unsigned side=0;side<2;side++){Dir n=normal*(side?-1.:1.),u,v;unit(cross(n,std::abs(n.y)<.8?Dir{0,1,0}:Dir{1,0,0}),u);v=cross(n,u);
    for(unsigned y=0;y<=N;y++)for(unsigned x=0;x<=N;x++){
     auto& k=nodes_[offsets_[i]+side*(N+1)*(N+1)+y*(N+1)+x];++stats_.nodes;
     // A closed dielectric's interior face orientation is not guaranteed by
     // the historical Panel contract. Unqualified dielectric receivers are
     // excluded altogether, and are opaque blockers until reciprocity exists.
     if(p.medium)continue;
     Dir o=p.p+p.u*(double(x)/N)+p.v*(double(y)/N)+n*1e-6;
     for(unsigned j=0;j<R;j++){double r=std::sqrt((j+.5)/R),mu=std::sqrt(1-r*r);
      for(unsigned a=0;a<A;a++){double phi=2*skyPi*(a+.5*(j%2))/A;Dir d,raw=n*mu+(u*std::cos(phi)+v*std::sin(phi))*r;unit(raw,d);++stats_.rays;
       Hit h;bool hit=intersect(p_,o,d,h);
       if(masks(o,d,hit?h.t:1e30)){++stats_.apertureBlocked;continue;}
       if(hit){++stats_.geometryBlocked;continue;}
       ++stats_.escaped;double q=std::clamp(std::abs(d.y),0.,1.);k.horizon+=(1-q)*w;if(d.y>=0)k.zenith+=q*w;else k.ground+=q*w;
      }
     }
     if(k.support()>1+1e-12)throw std::logic_error("sky basis support");
    }
   }
  }
  if(stats_.rays!=stats_.geometryBlocked+stats_.apertureBlocked+stats_.escaped)throw std::logic_error("sky ledger");
 }
 bool matches(const Field&f,uint64_t generation)const{
  if(generation!=generation_||!f.isReady(generation)||!f.sidedIncident(generation)||f.sourceCone(generation)!=cone_)return false;
  const auto&p=f.viewPanels(generation);const auto&b=f.viewBeams(generation);
  if(p.size()!=p_.size()||b.size()!=beams_.size())return false;
  for(size_t i=0;i<p.size();i++)if(!panelEq(p[i],p_[i]))return false;
  for(size_t i=0;i<b.size();i++)if(!beamEq(b[i],beams_[i]))return false;
  return true;
 }
 const SkyBasis& at(unsigned i,unsigned x,unsigned y,unsigned side)const{
  if(i>=p_.size()||side>1||x>p_[i].grid||y>p_[i].grid)throw std::out_of_range("sky node");
  size_t w=p_[i].grid+1;return nodes_[offsets_[i]+side*w*w+y*w+x];
 }
 const SkyStats& stats()const{return stats_;}
 size_t bytes()const{return nodes_.capacity()*sizeof(SkyBasis)+offsets_.capacity()*sizeof(size_t)+p_.capacity()*sizeof(Panel)+beams_.capacity()*sizeof(Beam)+apertures_.capacity()*sizeof(Aperture);}
 unsigned radial()const{return radial_;}unsigned azimuth()const{return azimuth_;}
};
}

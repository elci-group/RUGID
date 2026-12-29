#pragma once
// Bounded camera-side evaluation of the same DLT0.3 energy partition.
// Incident field is immutable while workers sample. This is not a general BSDF.
#include "luminar-unified.hpp"
namespace luminar_view {
using namespace luminar_unified;
struct Stats {
 uint64_t rays=0,reflected=0,transmitted=0,tir=0,escaped=0,cut=0;
 unsigned first=UINT32_MAX,firstReflection=UINT32_MAX,firstTransmission=UINT32_MAX;
 RGB primaryDiffuse{},primaryReflection{},primaryTransmission{},unresolved{};
};
struct Config {unsigned depth=5;unsigned roughSamples=3;double cutoff=1e-5;};
class Snapshot {
 const std::vector<Panel> panels_;
 std::vector<std::vector<RGB>> incident_; // exact node irradiance / pi, combined once
 Config cfg_;
 double cap_=0;
 static constexpr double PI=3.14159265358979323846;
 static uint32_t mix(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
 static double rand01(uint32_t x){return (mix(x)+.5)/4294967296.;}
 RGB node(unsigned p,double u,double v) const{
  unsigned N=panels_[p].grid;double U=std::clamp(u,0.,1.)*N,V=std::clamp(v,0.,1.)*N;
  unsigned x=std::min(N-1,unsigned(U)),y=std::min(N-1,unsigned(V));U-=x;V-=y;
  RGB out{};for(unsigned i=0;i<2;++i)for(unsigned j=0;j<2;++j)out=out+incident_[p][(y+j)*(N+1)+x+i]*((i?U:1-U)*(j?V:1-V));return out;
 }
 Dir roughDir(Dir d,Dir n,double rough,unsigned k,unsigned N) const{
  Dir a,b;unit(cross(d,std::abs(d.y)<.8?Dir{0,1,0}:Dir{1,0,0}),a);b=cross(d,a);
  const double phi=k*2.399963229728653,rad=.45*rough*rough*std::sqrt((k+.5)/N);
  Dir o;unit(d+(a*std::cos(phi)+b*std::sin(phi))*rad,o);
  return o.dot(n)*d.dot(n)>0?o:d;
 }
 RGB ray(Dir o,Dir d,unsigned medium,unsigned depth,RGB weight,Stats &s,unsigned tag=0) const {
  ++s.rays;Hit h;if(!intersect(panels_,o,d,h)){++s.escaped;return {};}
  if(depth==0)s.first=h.panel;
  if(depth==1&&tag==1&&s.firstReflection==UINT32_MAX)s.firstReflection=h.panel;
  if(depth==1&&tag==2&&s.firstTransmission==UINT32_MAX)s.firstTransmission=h.panel;
  return surface(h,o+d*h.t,d,medium,depth,weight,s);
 }
 RGB surface(const Hit&h,Dir point,Dir d,unsigned medium,unsigned depth,RGB weight,Stats&s)const{
  auto& p=panels_[h.panel];if(medium&&p.medium&&medium!=p.medium)throw std::logic_error("nested medium");
  Collision c;if(!collide(p.m,{1,1,1},d,p.normal(),medium&&medium==p.medium,c))throw std::logic_error("camera collision");
  if(c.totalInternal)++s.tir;
  RGB diffuse=node(h.panel,h.u,h.v).mul(c.diffuse),R{},T{};
  auto recurse=[&](RGB share,Dir nd,unsigned nextMedium,unsigned t,unsigned samples)->RGB{
    if(share.peak()<=0)return {};
    RGB w=weight.mul(share);
    if(depth>=cfg_.depth||w.peak()<cfg_.cutoff){++s.cut;s.unresolved=s.unresolved+w;return {};}
    if(t==1)++s.reflected;else ++s.transmitted;
    RGB L{};for(unsigned k=0;k<samples;++k){Dir rd=samples>1?roughDir(nd,p.normal(),c.roughness,k,samples):nd;L=L+ray(point+rd*1e-6,rd,nextMedium,depth+1,w*(1./samples),s,t)*(1./samples);}
    return L.mul(share);
  };
  R=recurse(c.specular,c.reflected,medium,1,c.roughness>.00001?cfg_.roughSamples:1);
  T=recurse(c.transmitted,c.refracted,medium?0:p.medium,2,1);
  if(depth==0){s.primaryDiffuse=diffuse;s.primaryReflection=R;s.primaryTransmission=T;}
  RGB sum=diffuse+R+T;
  if(!valid(sum,cap_+1e-7))throw std::logic_error("camera radiance bound");
  return sum;
 }
public:
 explicit Snapshot(const Field&f,uint64_t g,Config cfg={}):panels_(f.viewPanels(g)),cfg_(cfg){
  if(cfg.depth>7||cfg.roughSamples<1||cfg.roughSamples>4||cfg.cutoff<0||cfg.cutoff>1||!dltFinite(cfg.cutoff))throw std::invalid_argument("camera cfg");
  for(unsigned i=0;i<panels_.size();++i){unsigned N=panels_[i].grid;incident_.emplace_back();for(unsigned y=0;y<=N;y++)for(unsigned x=0;x<=N;x++){
    RGB E{};for(unsigned b=0;b<8;b++)E=E+f.irradiance(i,x,y,b,g);
    for(unsigned c=0;c<3;c++){if(E[c]<-1e-8)throw std::logic_error("negative incident");E[c]=std::max(0.,E[c])/PI;}if(!valid(E,1e12))throw std::logic_error("incident field");
    incident_.back().push_back(E);cap_=std::max(cap_,E.peak());
  }}
 }
 double bound()const{return cap_;}
 size_t incidentBytes()const{size_t n=0;for(auto&a:incident_)n+=a.size()*sizeof(RGB);return n;}
 RGB trace(Dir origin,Dir direction,Stats&s,unsigned medium=0)const{Dir d;if(!finite(origin)||!finite(direction)||!unit(direction,d))throw std::invalid_argument("camera");s={};return ray(origin,d,medium,0,{1,1,1},s);}
 // Frame already selected primary geometry by raster depth. Preserve its coverage and
 // traverse the exact same remaining geometric panels, rather than screen-space lookup.
 RGB at(unsigned i,double uMetres,double vMetres,Dir eye,Stats &s) const{
  if(i>=panels_.size()||!finite(eye)||!dltFinite(uMetres)||!dltFinite(vMetres))throw std::invalid_argument("point");
  const auto&p=panels_[i];double u=std::clamp(uMetres/len(p.u),0.,1.),v=std::clamp(vMetres/len(p.v),0.,1.);Dir point=p.p+p.u*u+p.v*v,d;if(!unit(point-eye,d))throw std::invalid_argument("eye at hit");
  s={};s.first=i;s.rays=1;return surface(Hit{i,0,u,v},point,d,0,0,{1,1,1},s);
 }
};
}

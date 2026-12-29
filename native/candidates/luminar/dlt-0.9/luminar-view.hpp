#pragma once
// Bounded camera-side evaluation of the same DLT0.3 energy partition.
// Incident field is immutable while workers sample. This is not a general BSDF.
#include "luminar-unified.hpp"
#include "sky-incident.hpp"
namespace luminar_view {
using namespace luminar_unified;
struct Stats {
 uint64_t rays=0,reflected=0,transmitted=0,tir=0,escaped=0,cut=0;
 uint64_t apertureHits=0,skyHits=0;
 unsigned firstSource=UINT32_MAX;
 unsigned first=UINT32_MAX,firstReflection=UINT32_MAX,firstTransmission=UINT32_MAX;
 RGB primaryDiffuse{},primaryReflection{},primaryTransmission{},unresolved{};
};
struct Config {unsigned depth=5;unsigned roughSamples=3;double cutoff=1e-5;
 // Sky remains view-only unless an explicit, matched SkyIncident is supplied.
 double apertureHalfAngle=0; RGB skyHorizon{},skyZenith{},skyGround{};
};
class Snapshot {
 const std::vector<Panel> panels_;
 struct Aperture {Beam beam;Dir axis;double cosAngle;RGB radiance;};
 std::vector<Aperture> apertures_;
 // Per-panel-side node store; unlit sides remain empty. For partially lit
 // sides, keep a 64-node rank mask only if its exact packed cost is lower.
 struct Nodes {
  std::vector<RGB> dense,values;
  std::vector<uint64_t> mask;
  std::vector<uint32_t> base;
  static unsigned pop64(uint64_t x){return pop16(uint32_t(x)&65535u)+pop16(uint32_t(x>>16)&65535u)+pop16(uint32_t(x>>32)&65535u)+pop16(uint32_t(x>>48)&65535u);}
  RGB get(size_t k)const{if(!mask.empty()){uint64_t m=mask[k/64],bit=uint64_t(1)<<(k%64);return (m&bit)?values[base[k/64]+pop64(m&(bit-1))]:RGB{};}return dense.empty()?RGB{}:dense[k];}
  void pack(){
   if(dense.empty())return;const size_t blocks=(dense.size()+63)/64;
   std::vector<uint64_t> m(blocks);std::vector<uint32_t> b(blocks+1);
   for(size_t i=0;i<dense.size();++i)if(dense[i].peak()>0)m[i/64]|=uint64_t(1)<<(i%64);
   for(size_t i=0;i<blocks;++i)b[i+1]=b[i]+pop64(m[i]);
   if(m.capacity()*8+b.capacity()*4+size_t(b.back())*sizeof(RGB)>=dense.size()*sizeof(RGB)){std::vector<RGB>(dense).swap(dense);return;}
   values.reserve(b.back());for(auto&x:dense)if(x.peak()>0)values.push_back(x);
   mask=std::move(m);base=std::move(b);std::vector<RGB>().swap(dense);
  }
  size_t bytes()const{return dense.size()*sizeof(RGB)+values.capacity()*sizeof(RGB)+mask.capacity()*8+base.capacity()*4;}
  size_t allocatedBytes()const{return dense.capacity()*sizeof(RGB)+values.capacity()*sizeof(RGB)+mask.capacity()*8+base.capacity()*4;}
  bool packed()const{return !mask.empty();}
 };
 std::vector<Nodes> incident_,reverse_; bool sided_=false; // exact node irradiance / pi, combined once
 Config cfg_;
 double cap_=0;
 static constexpr double PI=3.14159265358979323846;
 static uint32_t mix(uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;return x^(x>>16);}
 static double rand01(uint32_t x){return (mix(x)+.5)/4294967296.;}
 RGB node(unsigned p,double u,double v,unsigned side) const{
  const auto& data=(sided_&&side?reverse_:incident_)[p];
  unsigned N=panels_[p].grid;double U=std::clamp(u,0.,1.)*N,V=std::clamp(v,0.,1.)*N;
  unsigned x=std::min(N-1,unsigned(U)),y=std::min(N-1,unsigned(V));U-=x;V-=y;
  RGB out{};for(unsigned i=0;i<2;++i)for(unsigned j=0;j<2;++j)out=out+data.get((y+j)*(N+1)+x+i)*((i?U:1-U)*(j?V:1-V));return out;
 }
 Dir roughDir(Dir d,Dir n,double rough,unsigned k,unsigned N) const{
  Dir a,b;unit(cross(d,std::abs(d.y)<.8?Dir{0,1,0}:Dir{1,0,0}),a);b=cross(d,a);
  const double phi=k*2.399963229728653,rad=.45*rough*rough*std::sqrt((k+.5)/N);
  Dir o;unit(d+(a*std::cos(phi)+b*std::sin(phi))*rad,o);
  return o.dot(n)*d.dot(n)>0?o:d;
 }
 RGB environment(Dir d,Stats&s)const{
  RGB out=skyBoundary(d,cfg_.skyHorizon,cfg_.skyZenith,cfg_.skyGround);
  if(out.peak()>0)++s.skyHits;
  return out;
 }
 // A beam represents a virtual rectangular source, not an opaque luminaire mesh.
 // Its finite angular support is explicitly opt-in. Non-emitting directions are transparent.
 bool aperture(Dir o,Dir d,double limit,RGB &L,unsigned &id)const{
  bool found=false;
  for(unsigned i=0;i<apertures_.size();++i){auto& a=apertures_[i];auto& b=a.beam;
   if((d*(-1.)).dot(a.axis)<a.cosAngle)continue;
   double t,u,v;
   if((triHit(o,d,b.p,b.p+b.u,b.p+b.u+b.v,t,u,v)&&t<limit-1e-7)||
      (triHit(o,d,b.p,b.p+b.u+b.v,b.p+b.v,t,u,v)&&t<limit-1e-7)){
     limit=t;L=a.radiance;id=i;found=true;
   }
  }return found;
 }
 RGB ray(Dir o,Dir d,unsigned medium,unsigned depth,RGB weight,Stats &s,unsigned tag=0) const {
  ++s.rays;Hit h;bool surfaceFound=intersect(panels_,o,d,h);RGB emission{};unsigned source=UINT32_MAX;
  if(!medium&&!apertures_.empty()&&aperture(o,d,surfaceFound?h.t:1e30,emission,source)){++s.apertureHits;if(s.firstSource==UINT32_MAX)s.firstSource=source;return emission;}
  if(!surfaceFound){++s.escaped;if(medium){s.unresolved=s.unresolved+weight;return {};}return environment(d,s);}
  if(depth==0)s.first=h.panel;
  if(depth==1&&tag==1&&s.firstReflection==UINT32_MAX)s.firstReflection=h.panel;
  if(depth==1&&tag==2&&s.firstTransmission==UINT32_MAX)s.firstTransmission=h.panel;
  return surface(h,o+d*h.t,d,medium,depth,weight,s);
 }
 RGB surface(const Hit&h,Dir point,Dir d,unsigned medium,unsigned depth,RGB weight,Stats&s)const{
  auto& p=panels_[h.panel];if(medium&&p.medium&&medium!=p.medium)throw std::logic_error("nested medium");
  Collision c;if(!collide(p.m,{1,1,1},d,p.normal(),medium&&medium==p.medium,c))throw std::logic_error("camera collision");
  if(c.totalInternal)++s.tir;
  RGB diffuse=node(h.panel,h.u,h.v,sided_&&d.dot(p.normal())>0?1u:0u).mul(c.diffuse),R{},T{};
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
 explicit Snapshot(const Field&f,uint64_t g,Config cfg={},const SkyIncident* sky=nullptr):panels_(f.viewPanels(g)),cfg_(cfg){
  if(cfg.depth>7||cfg.roughSamples<1||cfg.roughSamples>4||cfg.cutoff<0||cfg.cutoff>1||!dltFinite(cfg.cutoff))throw std::invalid_argument("camera cfg");
  if(!dltFinite(cfg.apertureHalfAngle)||cfg.apertureHalfAngle<0||cfg.apertureHalfAngle>=PI/2||
    !valid(cfg.skyHorizon,1e12)||!valid(cfg.skyZenith,1e12)||!valid(cfg.skyGround,1e12))throw std::invalid_argument("camera boundary");
  if(f.sourceCone(g)>0&&cfg.apertureHalfAngle!=f.sourceCone(g))throw std::invalid_argument("source/camera cone mismatch");
  cap_=std::max({cfg.skyHorizon.peak(),cfg.skyZenith.peak(),cfg.skyGround.peak()});
  if(cfg.apertureHalfAngle>0)for(auto& b:f.viewBeams(g)){
    Dir axis,n;unit(b.d,axis);unit(cross(b.u,b.v),n);double normalCos=std::abs(axis.dot(n));
    double sn=std::sin(cfg.apertureHalfAngle);
    // Cosine-integral over a cone entirely inside the emitting halfspace:
    // flux = radiance * area * pi * sin(theta)^2 * |normal dot axis|.
    if(normalCos<=sn+1e-9)throw std::invalid_argument("aperture cone crosses hemisphere");
    double denom=len(cross(b.u,b.v))*PI*sn*sn*normalCos;
    RGB L=b.flux*(1./denom);if(!valid(L,1e12))throw std::invalid_argument("aperture radiance");
    apertures_.push_back({b,axis,std::cos(cfg.apertureHalfAngle),L});cap_=std::max(cap_,L.peak());
  }
  sided_=f.sidedIncident(g);
  if(sky&&(cfg.apertureHalfAngle!=f.sourceCone(g)||!sky->matches(f,g)))throw std::invalid_argument("stale or mismatched sky field");
  // Keep old scalar field and exact sum order when disabled. For enabled sided fields,
  // represent entirely unlit panel sides as empty vectors (zero-radiance terminals).
  auto readSide=[&](unsigned i,unsigned N,unsigned side,Nodes& data){
   bool any=false;for(unsigned y=0;y<=N;y++)for(unsigned x=0;x<=N;x++){
    RGB E{};for(unsigned b=0;b<8;b++)E=E+(sided_?f.irradianceSide(i,x,y,b,side,g):f.irradiance(i,x,y,b,g));
    for(unsigned c=0;c<3;c++){if(E[c]<-1e-8)throw std::logic_error("negative incident");E[c]=std::max(0.,E[c])/PI;}
    if(sky)E=E+sky->at(i,x,y,side).eval(cfg_.skyHorizon,cfg_.skyZenith,cfg_.skyGround);
    if(!valid(E,1e12))throw std::logic_error("incident field");data.dense.push_back(E);cap_=std::max(cap_,E.peak());any|=E.peak()>0;
   }
   if(sided_&&!any)std::vector<RGB>().swap(data.dense);else if(f.sparseIncident(g))data.pack();
  };
  for(unsigned i=0;i<panels_.size();++i){unsigned N=panels_[i].grid;incident_.emplace_back();readSide(i,N,0,incident_.back());if(sided_){reverse_.emplace_back();readSide(i,N,1,reverse_.back());}}

 }
 double bound()const{return cap_;}
 size_t incidentAllocatedBytes()const{size_t n=incident_.capacity()*sizeof(Nodes)+reverse_.capacity()*sizeof(Nodes);for(auto&a:incident_)n+=a.allocatedBytes();for(auto&a:reverse_)n+=a.allocatedBytes();return n;}
 size_t packedSides()const{size_t n=0;for(auto&a:incident_)n+=a.packed();for(auto&a:reverse_)n+=a.packed();return n;}
 size_t incidentBytes()const{size_t n=0;for(auto&a:incident_)n+=a.bytes();for(auto&a:reverse_)n+=a.bytes();return n;}
 RGB trace(Dir origin,Dir direction,Stats&s,unsigned medium=0)const{Dir d;if(!finite(origin)||!finite(direction)||!unit(direction,d))throw std::invalid_argument("camera");s={};return ray(origin,d,medium,0,{1,1,1},s);}
 // Frame already selected primary geometry by raster depth. Preserve its coverage and
 // traverse the exact same remaining geometric panels, rather than screen-space lookup.
 RGB at(unsigned i,double uMetres,double vMetres,Dir eye,Stats &s) const{
  if(i>=panels_.size()||!finite(eye)||!dltFinite(uMetres)||!dltFinite(vMetres))throw std::invalid_argument("point");
  const auto&p=panels_[i];double u=std::clamp(uMetres/len(p.u),0.,1.),v=std::clamp(vMetres/len(p.v),0.,1.);Dir point=p.p+p.u*u+p.v*v,d;if(!unit(point-eye,d))throw std::invalid_argument("eye at hit");
  s={};s.rays=1;RGB emission{};unsigned source=UINT32_MAX;
  if(!apertures_.empty()&&aperture(eye,d,len(point-eye),emission,source)){++s.apertureHits;s.firstSource=source;return emission;}
  s.first=i;return surface(Hit{i,0,u,v},point,d,0,0,{1,1,1},s);
 }
};
}

#pragma once
// Unified differential radiance transport: one incident flux partition, one path queue.
// Diffuse cosine-hemisphere quadrature shares the same geometry, cache, and termination ledger as R/T.
#include "texmat-dlt.hpp"
#include <map>
#include <functional>
#include <tuple>
namespace luminar_unified {
using namespace texmat_dlt;
inline Dir cross(Dir a,Dir b){return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline bool finite(Dir a){return dltFinite(a.x)&&dltFinite(a.y)&&dltFinite(a.z)&&std::max({std::abs(a.x),std::abs(a.y),std::abs(a.z)})<1e5;}
inline double len(Dir a){return std::sqrt(a.dot(a));}
struct Panel{
 Dir p,u,v; Material m; unsigned medium=0; // closed, disjoint dielectric volumes, 0 = opaque
 unsigned grid=32;
 bool sane()const{return finite(p)&&finite(u)&&finite(v)&&len(u)>.001&&len(v)>.001&&std::abs(u.dot(v))<1e-8*len(u)*len(v)&&m.sane()&&(m.transmitted.peak()==0||medium!=0)&&grid>=2&&grid<=96;}
 Dir normal()const{Dir n;unit(cross(u,v),n);return n;}
};
struct Beam{Dir p,u,v,d;RGB flux;unsigned samples=96;bool sane()const{Dir n;return finite(p)&&finite(u)&&finite(v)&&finite(d)&&unit(d,n)&&len(u)>.0001&&len(v)>.0001&&std::abs(u.dot(v))<1e-8*len(u)*len(v)&&valid(flux,1e8)&&samples>=4&&samples<=192;}};
struct Hit{unsigned panel=0; double t=1e30,u=0,v=0;};
inline bool triHit(Dir o,Dir d,Dir a,Dir b,Dir c,double& t,double& u,double& v){
 Dir e=b-a,f=c-a,h=cross(d,f);double det=e.dot(h);if(std::abs(det)<1e-12)return false;Dir s=o-a;u=s.dot(h)/det;if(u< -1e-10||u>1+1e-10)return false;Dir q=cross(s,e);v=d.dot(q)/det;if(v< -1e-10||u+v>1+1e-10)return false;t=f.dot(q)/det;return t>1e-7;
}
inline bool intersect(const std::vector<Panel>& p,Dir o,Dir d,Hit& h){
 h={};bool found=false;
 for(unsigned i=0;i<p.size();i++){auto& s=p[i];double t,a,b;
  if(triHit(o,d,s.p,s.p+s.u,s.p+s.u+s.v,t,a,b)&&t<h.t){h={i,t,a+b,b};found=true;}
  if(triHit(o,d,s.p,s.p+s.u+s.v,s.p+s.v,t,a,b)&&t<h.t){h={i,t,a,a+b};found=true;}
 }return found;
}
struct Ledger{RGB escaped{},absorbed{},diffuse{},truncated{};uint64_t rays=0,hits=0,reflected=0,transmitted=0,tir=0,diffuseRays=0;std::array<RGB,9> incidents{};std::array<RGB,8> arrivals{};std::array<std::array<RGB,3>,3> transitions{};RGB diffuseLaunched{};};
struct Config{unsigned depth=5;uint64_t maxRays=2000000;double cutoff=1e-11;size_t maxRecords=300000;unsigned diffuseSamples=4; double apertureHalfAngle=0; unsigned angularSamples=8;bool sidedIncident=false;bool sparseIncident=false;};
// Plane-projected uniform-radiance cone quadrature. Adjacent angular samples form
// opposite azimuth pairs. Sum of projected cosine weights is analytic for each aperture cell.
struct ConeSample{Dir d;double share;};
inline bool coneValid(const Beam&s,double theta,unsigned n){
 if(theta==0)return true;Dir axis,normal;
 return dltFinite(theta)&&theta>0&&theta<1.5707963267948966&&n>=2&&n<=32&&n%2==0&&
  unit(s.d,axis)&&unit(cross(s.u,s.v),normal)&&std::abs(axis.dot(normal))>std::sin(theta)+1e-9;
}
inline ConeSample coneSample(const Beam&s,double theta,unsigned n,uint32_t cell,unsigned k){
 Dir axis,normal,a,b;unit(s.d,axis);unit(cross(s.u,s.v),normal);
 if(theta==0)return{axis,1};if(!coneValid(s,theta,n)||k>=n)throw std::invalid_argument("cone");
 if(normal.dot(axis)<0)normal=normal*(-1);unit(cross(axis,std::abs(axis.y)<.8?Dir{0,1,0}:Dir{1,0,0}),a);b=cross(axis,a);
 // Uniform solid-angle strata in cos(theta), opposite azimuths guarantee projected flux weights.
 uint32_t seed=cell+0x9e3779b9u;seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;seed*=0x846ca68bu;seed^=seed>>16;
 const double rot=6.283185307179586*(seed+.5)/4294967296.;
 const unsigned pairs=n/2,j=k/2;
 // Rotate radial strata across cells by deterministic integer permutation: no fixed area-angle grid correlation.
 const unsigned radial=(j+cell%pairs)%pairs;
 const unsigned mirror=pairs-1-radial; double jitter=.5;
 if(radial!=mirror){uint32_t z=seed^(0x9e3779b9u*(1+std::min(radial,mirror)));z^=z>>16;z*=0x7feb352du;z^=z>>15;z*=0x846ca68bu;z^=z>>16;
  jitter=(z+.5)/4294967296.;if(radial>mirror)jitter=1-jitter;}
 // Complementary radial-bin jitter retains exactly the mean projected cosine per cell.
 const double ct=std::cos(theta),mu=ct+(1-ct)*(radial+jitter)/pairs,r=std::sqrt(std::max(0.,1-mu*mu));
 const double phi=rot+2.399963229728653*j;
 Dir q=axis*mu+(a*std::cos(phi)+b*std::sin(phi))*(k%2?-r:r), d;unit(q,d);
 const double den=n*axis.dot(normal)*(1+ct)*.5;
 return {d,d.dot(normal)/den};
}
struct Bounds {
 Dir lo{INFINITY,INFINITY,INFINITY},hi{-INFINITY,-INFINITY,-INFINITY};
 void include(Dir a){lo={std::min(lo.x,a.x),std::min(lo.y,a.y),std::min(lo.z,a.z)};hi={std::max(hi.x,a.x),std::max(hi.y,a.y),std::max(hi.z,a.z)};}
 void segment(Dir a,Dir d,double t){include(a);if(dltFinite(t))include(a+d*t);else include({d.x>0?INFINITY:d.x<0?-INFINITY:a.x,d.y>0?INFINITY:d.y<0?-INFINITY:a.y,d.z>0?INFINITY:d.z<0?-INFINITY:a.z});}
 bool overlaps(const Bounds& b)const{const double e=1e-5;return lo.x<=hi.x&&lo.y<=hi.y&&lo.z<=hi.z&&lo.x<=b.hi.x+e&&hi.x>=b.lo.x-e&&lo.y<=b.hi.y+e&&hi.y>=b.lo.y-e&&lo.z<=b.hi.z+e&&hi.z>=b.lo.z-e;}
};
inline Bounds bounds(const Panel& p){Bounds b;for(auto v:{p.p,p.p+p.u,p.p+p.v,p.p+p.u+p.v})b.include(v);return b;}
struct EscapeCone{
 Bounds origin,direction;
 void include(Dir o,Dir d){origin.include(o);direction.include(d);}
 bool overlaps(const Bounds& b)const{
  if(origin.lo.x>origin.hi.x)return false;
  double tlo=0,thi=INFINITY;constexpr double e=1e-5;
  // For each coordinate, intervals [origin.lo+t*dir.lo, origin.hi+t*dir.hi]
  // must intersect the box at the SAME nonnegative t. No correlation assumption.
  auto axis=[&](double ol,double oh,double dl,double dh,double bl,double bh){
   const double mn=bl-oh-e,mx=bh-ol+e; // dl*t <= mx; dh*t >= mn
   if(dl>0)thi=std::min(thi,mx/dl);else if(dl<0)tlo=std::max(tlo,mx/dl);else if(mx<0)return false;
   if(dh>0)tlo=std::max(tlo,mn/dh);else if(dh<0)thi=std::min(thi,mn/dh);else if(mn>0)return false;
   return tlo<=thi+e;
  };
  return axis(origin.lo.x,origin.hi.x,direction.lo.x,direction.hi.x,b.lo.x,b.hi.x)&&axis(origin.lo.y,origin.hi.y,direction.lo.y,direction.hi.y,b.lo.y,b.hi.y)&&axis(origin.lo.z,origin.hi.z,direction.lo.z,direction.hi.z,b.lo.z,b.hi.z);
 }
};
// Exact binary64 storage. A single packed offset/mode word per key; zero records omitted.
// Scalar channels are shared only on exact equality, no quantisation or lossy approximation.
struct Coefficients{
 std::vector<uint32_t> keys,offsets;
 std::vector<double> values;
 size_t scalar=0,rgb=0;
 size_t size()const{return keys.size();}
 size_t bytes()const{return keys.capacity()*4+offsets.capacity()*4+values.capacity()*8;}
 void add(uint32_t k,RGB e){
  if(e.peak()==0)return;if(!valid(e,9.000001))throw std::runtime_error("coefficient");
  bool same=e.r==e.g&&e.g==e.b;keys.push_back(k);offsets.push_back(uint32_t(values.size())*2+!same);values.push_back(e.r);if(same)++scalar;else {values.push_back(e.g);values.push_back(e.b);++rgb;}
 }
 RGB value(size_t i)const{uint32_t o=offsets.at(i);size_t j=o/2;double x=values.at(j);return (o&1)?RGB{x,values.at(j+1),values.at(j+2)}:RGB{x,x,x};}
 void seal(){std::vector<uint32_t>(keys).swap(keys);std::vector<uint32_t>(offsets).swap(offsets);std::vector<double>(values).swap(values);}
};
// Exact rank-coded active incident records. A key is (node, side, branch).
// The layout is determined by source coefficient support, NOT current source flux.
// A zero cue can therefore turn on without allocation or visibility retrace.
inline unsigned pop16(uint32_t x){x=x-((x>>1)&0x5555u);x=(x&0x3333u)+((x>>2)&0x3333u);x=(x+(x>>4))&0x0f0fu;x+=x>>8;return x&31u;}
struct IncidentGrid{
 std::vector<uint16_t> mask;
 std::vector<uint32_t> base;
 std::vector<RGB> values;
 bool active()const{return !mask.empty();}
 size_t bytes()const{return mask.capacity()*sizeof(uint16_t)+base.capacity()*sizeof(uint32_t)+values.capacity()*sizeof(RGB);}
 bool cheaper(size_t count,size_t denseCount)const{return mask.capacity()*sizeof(uint16_t)+base.capacity()*sizeof(uint32_t)+count*sizeof(RGB)<denseCount*sizeof(RGB);}
 void clear(){std::vector<uint16_t>().swap(mask);std::vector<uint32_t>().swap(base);std::vector<RGB>().swap(values);}
 uint32_t index(uint32_t k,unsigned stride)const{
  auto m=mask[k/stride];unsigned bit=1u<<(k%stride);
  if(!(m&bit))return UINT32_MAX;
  return base[k/stride]+pop16(m&(bit-1));
 }
 RGB get(uint32_t k,unsigned stride)const{auto i=index(k,stride);return i==UINT32_MAX?RGB{}:values[i];}
};
struct Response{Coefficients coefficients;Ledger ledger;std::array<Bounds,9> segments;std::array<EscapeCone,9> escapes;};
class Field{
 std::vector<Panel> p;std::vector<Beam> src;std::vector<uint32_t> offsets; std::vector<Response> cache;std::vector<RGB> out;IncidentGrid sparse;mutable std::vector<RGB> exportDense;bool ready=false;uint64_t gen=0;Config cfg;
 unsigned stride()const{return cfg.sidedIncident?16:8;}
 uint32_t key(unsigned panel,unsigned x,unsigned y,unsigned branch,unsigned side=0)const{return (offsets[panel]+y*(p[panel].grid+1)+x)*stride()+branch+8*side;}
 void add(std::map<uint32_t,RGB>& m,const Hit& h,unsigned branch,RGB e,unsigned side){
  unsigned N=p[h.panel].grid;double a=std::clamp(h.u,0.,1.)*N,b=std::clamp(h.v,0.,1.)*N;unsigned x=std::min(N-1,unsigned(a)),y=std::min(N-1,unsigned(b));
  a-=x;b-=y;for(unsigned j=0;j<2;j++)for(unsigned i=0;i<2;i++){double w=(i?a:1-a)*(j?b:1-b);if(w>0){auto k=key(h.panel,x+i,y+j,branch,side);m[k]=m[k]+e*w;if(m.size()>cfg.maxRecords)throw std::runtime_error("record budget");}}
 }
 static Dir scatter(Dir d,Dir n,double rough,uint32_t seed){
  // Deterministic bounded cone approximation; not measured microfacet BRDF.
  if(rough<.00001)return d;Dir a,b;unit(cross(d,std::abs(d.y)<.8?Dir{0,1,0}:Dir{1,0,0}),a);b=cross(d,a);
  auto rnd=[](uint32_t x){x^=x>>16;x*=0x7feb352du;x^=x>>15;x*=0x846ca68bu;x^=x>>16;return (x+.5)/4294967296.;};
  double theta=6.283185307179586*rnd(seed),r=.45*rough*rough*std::sqrt(rnd(seed^0xa53f791du));Dir z;unit(d+(a*std::cos(theta)+b*std::sin(theta))*r,z);
  // Do not leak reflection through the interface.
  if(z.dot(n)*d.dot(n)<=0)return d;return z;
 }
 Response build(const Beam& s,uint64_t& totalRays){
  struct Ray{Dir o,d;RGB e;unsigned mask,depth,medium;uint32_t id;unsigned prev=0,last=0;};
  Response r;auto& l=r.ledger;std::map<uint32_t,RGB> m;Dir d;unit(s.d,d);double weight=1./(s.samples*s.samples);
  std::vector<Ray> stack;stack.reserve(cfg.depth+2);
  for(unsigned j=0;j<s.samples;j++)for(unsigned i=0;i<s.samples;i++){
   unsigned cell=i+j*s.samples; unsigned A=cfg.apertureHalfAngle>0?cfg.angularSamples:1;
   // Legacy branch is the exact original operation/order. Cone rays use independently
   // generated path seeds and flux shares; source cue remains a linear coefficient update.
   for(unsigned k=0;k<A;k++){
   if(cfg.apertureHalfAngle==0)stack.push_back({s.p+s.u*((i+.5)/s.samples)+s.v*((j+.5)/s.samples),d,{weight,weight,weight},0,0,0,cell});
   else{auto co=coneSample(s,cfg.apertureHalfAngle,A,cell,k);double w=weight*co.share;
    stack.push_back({s.p+s.u*((i+.5)/s.samples)+s.v*((j+.5)/s.samples),co.d,{w,w,w},0,0,0,cell*A+k});}
   while(!stack.empty()){
    Ray ray=stack.back();stack.pop_back();if(++totalRays>cfg.maxRays)throw std::runtime_error("ray budget");++l.rays;
    Hit h;if(!intersect(p,ray.o,ray.d,h)){r.escapes[ray.depth].include(ray.o,ray.d);l.escaped=l.escaped+ray.e;continue;}r.segments[ray.depth].segment(ray.o,ray.d,h.t);++l.hits;l.incidents[ray.depth]=l.incidents[ray.depth]+ray.e;l.arrivals[ray.mask]=l.arrivals[ray.mask]+ray.e;if(ray.prev&&ray.last){auto index=[](unsigned bit){return bit==1?0u:bit==2?1u:2u;};auto& tr=l.transitions[index(ray.prev)][index(ray.last)];tr=tr+ray.e;}add(m,h,ray.mask,ray.e,cfg.sidedIncident&&ray.d.dot(p[h.panel].normal())>0?1u:0u);
    auto& surface=p[h.panel];if(surface.medium&&ray.medium&&surface.medium!=ray.medium)throw std::runtime_error("nested dielectric unsupported");
    Collision c;if(!collide(surface.m,ray.e,ray.d,surface.normal(),ray.medium&&ray.medium==surface.medium,c))throw std::runtime_error("invalid collision");
    l.absorbed=l.absorbed+c.absorbed;if(c.totalInternal)++l.tir;
    auto branch=[&](RGB e,Dir nd,unsigned bit){if(e.peak()==0)return;if(ray.depth>=cfg.depth||e.peak()<cfg.cutoff){l.truncated=l.truncated+e;return;}if(bit==1){++l.reflected;nd=scatter(nd,p[h.panel].normal(),c.roughness,ray.id^(ray.depth*0x9e3779b9u));}else if(bit==2)++l.transmitted;else{++l.diffuseRays;l.diffuseLaunched=l.diffuseLaunched+e;}
      Dir point=ray.o+ray.d*h.t;stack.push_back({point+nd*1e-6,nd,e,ray.mask|bit,ray.depth+1,bit==2?(ray.medium?0:surface.medium):ray.medium,ray.id*1664525u+1013904223u+bit,ray.last,bit});};
    branch(c.specular,c.reflected,1);branch(c.transmitted,c.refracted,2);
    if(cfg.diffuseSamples==0)l.diffuse=l.diffuse+c.diffuse; // exact legacy removal, tested against 0.2
    else if(c.diffuse.peak()>0){
     // Equal-weight stratified cosine sampling, independently jittered radial strata
     // and rotated low-discrepancy azimuth per path; deterministic, not temporal noise.
     // Diffuse remains on incident side; in-medium rays retain their medium.
     Dir n=surface.normal();if(ray.d.dot(n)>0)n=n*(-1);Dir a,b;
     if(!unit(cross(n,std::abs(n.y)<.8?Dir{0,1,0}:Dir{1,0,0}),a))throw std::runtime_error("basis");b=cross(n,a);
     uint32_t seed=ray.id^(ray.depth*0x85ebca6bu);seed^=seed>>16;seed*=0x7feb352du;seed^=seed>>15;
     double rotation=6.283185307179586*(seed+.5)/4294967296.;
     RGB each=c.diffuse*(1./cfg.diffuseSamples);
     for(unsigned k=0;k<cfg.diffuseSamples;k++){
      uint32_t scramble=seed^(0x27d4eb2du*(k+1u));scramble^=scramble>>16;scramble*=0x846ca68bu;scramble^=scramble>>16;
      double jitter=(scramble+.5)/4294967296.;
      double radial=(k+jitter)/cfg.diffuseSamples,phi=rotation+2.399963229728653*k;
      Dir d=a*(std::sqrt(radial)*std::cos(phi))+b*(std::sqrt(radial)*std::sin(phi))+n*std::sqrt(1-radial),nd;
      if(!unit(d,nd)||nd.dot(n)<=0)throw std::runtime_error("diffuse dir");
      // Different path seeds even for same scatter event type at one interface.
      uint32_t id0=ray.id;ray.id^=uint32_t(0x9e3779b9u*(k+1u));branch(each,nd,4);ray.id=id0;
     }
    }
   }
   }
  }
  for(auto& kv:m){if(kv.second.peak()==0)continue;r.coefficients.add(kv.first,kv.second);auto decoded=r.coefficients.value(r.coefficients.size()-1);if(decoded.r!=kv.second.r||decoded.g!=kv.second.g||decoded.b!=kv.second.b)throw std::runtime_error("coefficient codec");}r.coefficients.seal();
  return r;
 }
 RGB valueAt(uint32_t k)const{return sparse.active()?sparse.get(k,stride()):out[k];}
 void addAt(uint32_t k,RGB delta){
  if(sparse.active()){auto i=sparse.index(k,stride());if(i==UINT32_MAX)throw std::logic_error("sparse support");
   sparse.values[i]=sparse.values[i]+delta;if(!exportDense.empty())exportDense[k]=sparse.values[i];}
  else out[k]=out[k]+delta;
 }
 void aggregate(){
  size_t count=0;for(auto& c:cache){count+=c.coefficients.size();if(count>cfg.maxRecords)throw std::runtime_error("total record budget");}
  const size_t nodes=offsets.back(),dense=nodes*stride();
  std::vector<RGB>().swap(exportDense);
  if(cfg.sparseIncident){
   IncidentGrid next;next.mask.assign(nodes,0);next.base.resize(nodes+1);
   for(auto& c:cache)for(auto k:c.coefficients.keys){if(k>=dense)throw std::logic_error("key range");next.mask[k/stride()]|=uint16_t(1u<<(k%stride()));}
   for(size_t i=0;i<nodes;++i)next.base[i+1]=next.base[i]+pop16(next.mask[i]);
   // Dense fallback when the exact compact representation would cost more.
   size_t n=next.base.back();if(next.cheaper(n,dense)){
    next.values.assign(n,{});sparse=std::move(next);std::vector<RGB>().swap(out);
   }else{sparse.clear();out.assign(dense,{});}
  }else {sparse.clear();out.assign(dense,{});}
  for(unsigned i=0;i<src.size();i++)for(size_t j=0;j<cache[i].coefficients.size();j++){
   auto& c=cache[i].coefficients;auto k=c.keys[j];addAt(k,c.value(j).mul(src[i].flux));}
 }
public:
 uint64_t sourceUpdates=0,traceRays=0,geometryBuilds=0,lastMoveRays=0,lastMoveSources=0;
 bool isReady(uint64_t g)const{return ready&&g==gen;}
 bool invalidate(uint64_t next){if(next<=gen)return false;ready=false;gen=next;return true;}
 bool bake(std::vector<Panel> panels,std::vector<Beam> sources,Config c,uint64_t generation){
  if(generation<gen||ready||panels.empty()||panels.size()>64||sources.empty()||sources.size()>16||c.depth>8||c.maxRays<1||c.maxRays>8000000||c.maxRecords<1||c.maxRecords>300000||c.diffuseSamples>16||!dltFinite(c.cutoff)||c.cutoff<0||c.cutoff>1e-4)return false;
  for(auto& a:panels)if(!a.sane())return false;for(auto& a:sources)if(!a.sane()||!coneValid(a,c.apertureHalfAngle,c.angularSamples))return false;
  // Build privately. Invalid or exhausted candidate cannot publish partial light.
  Field t;t.p=std::move(panels);t.src=std::move(sources);t.cfg=c;t.gen=generation;t.offsets={0};
  for(auto& a:t.p)t.offsets.push_back(t.offsets.back()+(a.grid+1)*(a.grid+1));
  if(t.offsets.back()>100000)return false;
  try{for(auto& s:t.src)t.cache.push_back(t.build(s,t.traceRays));t.aggregate();}catch(const std::exception&){return false;}
  t.geometryBuilds=geometryBuilds+1;t.ready=true;*this=std::move(t);return true;
 }
 // Translate an opaque panel with unchanged shape/material. A bounded per-order union
 // of every finite ray segment plus conservative infinite escape bounds determines
 // dependencies. Swept old/new endpoint boxes are enough for this discrete new epoch.
 // No visibility cache survives when a potentially affected path has not been rebuilt.
 bool movePanel(unsigned id,Dir newOrigin,uint64_t next){
  if(!ready||next<=gen||id>=p.size()||p[id].medium||!finite(newOrigin))return false;
  Panel revised=p[id];revised.p=newOrigin;if(!revised.sane())return false;
  Bounds old=bounds(p[id]),fresh=bounds(revised);std::vector<unsigned> affected;
  for(unsigned i=0;i<cache.size();i++){bool yes=false;for(auto& b:cache[i].segments)yes|=b.overlaps(old)||b.overlaps(fresh);for(auto& b:cache[i].escapes)yes|=b.overlaps(old)||b.overlaps(fresh);if(yes)affected.push_back(i);}
  ready=false;gen=next;p[id]=revised;lastMoveRays=0;lastMoveSources=affected.size();
  try{for(unsigned i:affected)cache[i]=build(src[i],lastMoveRays);aggregate();}catch(const std::exception&){return false;}
  ++geometryBuilds;ready=true;return true;
 }
 // Material-only change: a formerly perfectly absorbing panel also has an incident segment;
 // the dependency cannot be missed merely because it had no reflected output.
 bool editOpaqueMaterial(unsigned id,Material m,uint64_t next){
  if(!ready||next<=gen||id>=p.size()||p[id].medium||m.transmitted.peak()!=0||!m.sane())return false;
  Bounds box=bounds(p[id]);std::vector<unsigned> affected;
  for(unsigned i=0;i<cache.size();i++){bool yes=false;for(auto& b:cache[i].segments)yes|=b.overlaps(box);for(auto& b:cache[i].escapes)yes|=b.overlaps(box);if(yes)affected.push_back(i);}
  ready=false;gen=next;p[id].m=m;lastMoveRays=0;lastMoveSources=affected.size();
  try{for(unsigned i:affected)cache[i]=build(src[i],lastMoveRays);aggregate();}catch(const std::exception&){return false;}
  ++geometryBuilds;ready=true;return true;
 }
 bool cue(unsigned id,RGB flux,uint64_t generation){
  if(!isReady(generation)||id>=src.size()||!valid(flux,1e8))return false;
  RGB delta=flux-src[id].flux;auto& c=cache[id].coefficients;for(size_t j=0;j<c.size();j++){auto k=c.keys[j];addAt(k,c.value(j).mul(delta));}
  src[id].flux=flux;if(++sourceUpdates%64==0)aggregate();return true;
 }
 RGB flux(unsigned panel,unsigned x,unsigned y,unsigned branch,uint64_t generation)const{
  if(!isReady(generation)||panel>=p.size()||x>p[panel].grid||y>p[panel].grid||branch>7)throw std::logic_error("invalid or stale field");
  RGB a=valueAt(key(panel,x,y,branch));
  return cfg.sidedIncident?a+valueAt(key(panel,x,y,branch,1)):a;
 }
 RGB irradiance(unsigned panel,unsigned x,unsigned y,unsigned branch,uint64_t generation)const{
  RGB a=flux(panel,x,y,branch,generation);const auto& q=p[panel];double N=q.grid;
  double area=len(cross(q.u,q.v))/(N*N)*(x==0||x==q.grid?.5:1)*(y==0||y==q.grid?.5:1);return a*(1/area);
 }
 // Front means incidence entering the panel from its geometric normal's half-space.
 // Side is not an opaque material ID; closed medium surfaces retain their oriented geometry.
 bool sidedIncident(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return cfg.sidedIncident;}
 RGB fluxSide(unsigned panel,unsigned x,unsigned y,unsigned branch,unsigned side,uint64_t g)const{
  if(!isReady(g)||!cfg.sidedIncident||side>1||panel>=p.size()||x>p[panel].grid||y>p[panel].grid||branch>7)throw std::logic_error("invalid sided incident request");
  return valueAt(key(panel,x,y,branch,side));
 }
 RGB irradianceSide(unsigned panel,unsigned x,unsigned y,unsigned branch,unsigned side,uint64_t g)const{
  RGB a=fluxSide(panel,x,y,branch,side,g);const auto&q=p[panel];double N=q.grid;
  double area=len(cross(q.u,q.v))/(N*N)*(x==0||x==q.grid?.5:1)*(y==0||y==q.grid?.5:1);return a*(1/area);
 }
 const std::vector<Response>& responses(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return cache;}
 size_t dependencyBytes(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return cache.size()*(sizeof(Response::segments)+sizeof(Response::escapes));}
 size_t coefficientBytes(uint64_t g)const{size_t n=0;for(auto& r:responses(g))n+=r.coefficients.bytes();return n;}
 double sourceCone(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return cfg.apertureHalfAngle;}
 const std::vector<Beam>& viewBeams(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return src;}
 const std::vector<Panel>& viewPanels(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return p;}
 // Scalar queries never allocate a dense array. Existing dense inspection API
 // remains available, explicitly materializing a debug export in sparse mode.
 // Field mutation and output()/releaseDenseExport() must be externally serialized,
 // as for the prior mutable Field. Immutable camera snapshots need no export.
 bool sparseIncident(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return cfg.sparseIncident;}
 bool packedIncident(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return sparse.active();}
 size_t incidentBytes(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return sparse.bytes()+out.capacity()*sizeof(RGB)+exportDense.capacity()*sizeof(RGB);}
 size_t debugExportBytes(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return exportDense.capacity()*sizeof(RGB);}
 size_t activeIncidentRecords(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");return sparse.active()?sparse.values.size():out.size();}
 void releaseDenseExport(uint64_t g)const{if(!isReady(g))throw std::logic_error("stale");std::vector<RGB>().swap(exportDense);}
 const std::vector<RGB>& output(uint64_t g)const{
  if(!isReady(g))throw std::logic_error("stale");if(!sparse.active())return out;
  if(exportDense.empty()){
   exportDense.assign(size_t(offsets.back())*stride(),{});
   for(uint32_t k=0;k<exportDense.size();++k)exportDense[k]=sparse.get(k,stride());
  }return exportDense;
 }
};
}

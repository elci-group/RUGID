#pragma once
#include "texmat-dlt.hpp"
#include <functional>
#include <queue>
#include <chrono>
namespace luminar_dlt {
using namespace texmat_dlt;
struct Patch{Dir p,n;double area;Material m;};
struct Source{Dir p,axis;RGB flux;bool directional=true;};
struct Config{unsigned maxNodes=1400,maxSources=32,maxRays=2000000,bounces=5;double maxDistance=65,minDistance=1,escapeTolerance=1e-8;};
struct Edge{uint16_t target;float share;};
struct Stats{uint64_t rays=0,blocked=0,edges=0,rows=0,sourceBuilds=0,deltaSourceUpdates=0,materialEdits=0;double maxRowSum=0,maxEnergyResidual=0,maxTruncatedCoefficient=0;};
struct Response{Packed direct,indirect;std::vector<uint8_t> depends;std::array<RGB,13> orderTotals{};};
struct Result{std::vector<RGB> direct,indirect;};
class Graph {
 Config cfg;std::vector<Patch> p;std::vector<Source> s;std::vector<std::vector<Edge>> rows,roots;
 std::vector<Response> caches;Result result;bool ready=false;uint64_t generation=0;
 using Vis=std::function<bool(Dir,Dir)>;
 static constexpr double Pi=3.14159265358979323846;
 static bool sanePos(Dir x){return dltFinite(x.x)&&dltFinite(x.y)&&dltFinite(x.z)&&std::max({std::abs(x.x),std::abs(x.y),std::abs(x.z)})<=1e6;}
 std::vector<Edge> makeRow(Dir pt,const Dir* axis,bool directional,int skip,const Vis& vis){
  std::vector<std::pair<unsigned,double>> possible;double total=0;
  for(unsigned j=0;j<p.size();j++){
   if(int(j)==skip)continue;Dir q=p[j].p-pt;double d2=q.dot(q);
   if(d2<.0001||d2>cfg.maxDistance*cfg.maxDistance)continue;
   Dir d=q*(1/std::sqrt(d2));
   double receive=std::max(0.,p[j].n.dot(d*(-1)));
   double emit=directional?std::max(0.,axis->dot(d)):1.;
   if(receive*emit<=1e-10)continue;
   const double share=std::min(1.,p[j].area*receive*emit/((directional?Pi:4*Pi)*std::max(d2,cfg.minDistance*cfg.minDistance)));
   possible.emplace_back(j,share);total+=share;
  }
  std::vector<Edge> ret;double sum=0;
  for(auto [j,f]:possible){
   if(++stats.rays>cfg.maxRays)throw std::runtime_error("ray budget");
   if(!vis(pt,p[j].p)){++stats.blocked;continue;}
   float share=float(f/std::max(1.,total));ret.push_back({uint16_t(j),share});sum+=share;
  }
  // Float quantization may round upwards. Scale down by a conservative margin.
  if(sum>1){double correction=(1-1e-7)/sum;for(auto& e:ret)e.share=float(e.share*correction);}
  sum=0;for(auto& e:ret)sum+=e.share;
  if(sum>1+1e-12)throw std::runtime_error("row energy");
  stats.maxRowSum=std::max(stats.maxRowSum,sum);stats.edges+=ret.size();stats.rows++;return ret;
 }
 Response compile(unsigned id){
  size_t n=p.size();Response out;out.depends.assign(n,0);
  std::vector<RGB> cur(n),next(n),direct(n),indirect(n);
  for(auto e:roots[id])cur[e.target]=cur[e.target]+RGB{e.share,e.share,e.share};
  direct=cur;for(auto value:direct)out.orderTotals[0]=out.orderTotals[0]+value;
  // Topological dependency independent of intensity and reflectance: a formerly black patch can later become reflective.
  std::vector<int> distance(n,-1);std::queue<unsigned> queue;
  for(auto e:roots[id]){if(distance[e.target]<0){distance[e.target]=0;queue.push(e.target);}}
  while(!queue.empty()){unsigned i=queue.front();queue.pop();if(unsigned(distance[i])>=cfg.bounces)continue;out.depends[i]=1;for(auto e:rows[i])if(distance[e.target]<0){distance[e.target]=distance[i]+1;queue.push(e.target);}}
  RGB truncated{};
  for(unsigned k=0;k<cfg.bounces;k++){
   std::fill(next.begin(),next.end(),RGB{});RGB before{},after{},nonDiffuse{},escaped{};
   for(unsigned i=0;i<n;i++){
    before=before+cur[i];RGB outgoing=cur[i].mul(p[i].m.diffuse);nonDiffuse=nonDiffuse+cur[i]-outgoing;
    double delivered=0;for(auto e:rows[i]){next[e.target]=next[e.target]+outgoing*e.share;delivered+=e.share;}
    escaped=escaped+outgoing*std::max(0.,1-delivered);
   }
   for(unsigned i=0;i<n;i++){after=after+next[i];indirect[i]=indirect[i]+next[i];}
   RGB residual=before-after-nonDiffuse-escaped;for(int j=0;j<3;j++)stats.maxEnergyResidual=std::max(stats.maxEnergyResidual,std::abs(residual[j]));
   out.orderTotals[k+1]=after;cur.swap(next);truncated=after;
  }
  // Bound stored per-order aggregate; aggregate paths can revisit a node, so
  // the sum across bounces may exceed 1. Scaling factor is cfg.bounces+1.
  double scale=double(cfg.bounces+1);
  for(unsigned i=0;i<n;i++){out.direct.add(direct[i]);out.indirect.add(indirect[i]*(1/scale));}
  stats.maxTruncatedCoefficient=std::max(stats.maxTruncatedCoefficient,truncated.peak());
  out.direct.seal();out.indirect.seal();std::vector<uint8_t>(out.depends).swap(out.depends);++stats.sourceBuilds;return out;
 }
 void reaggregate(){result.direct.assign(p.size(),{});result.indirect.assign(p.size(),{});for(unsigned i=0;i<s.size();i++)for(unsigned j=0;j<p.size();j++){result.direct[j]=result.direct[j]+s[i].flux.mul(caches[i].direct.get(j));result.indirect[j]=result.indirect[j]+s[i].flux.mul(caches[i].indirect.get(j))*double(cfg.bounces+1);}}
public:
 Stats stats;
 bool isReady(uint64_t g)const{return ready&&generation==g;}
 const auto& samples()const{return p;}
 const auto& responses()const{return caches;}
 const Result& output()const{if(!ready)throw std::logic_error("stale geometry");return result;}
 uint64_t geometryGeneration()const{return generation;}
 size_t cacheBytes()const{size_t n=0;for(auto& c:caches)n+=c.direct.stats.bytes+c.indirect.stats.bytes+c.depends.size();return n;}
 size_t cacheCapacityBytes()const{size_t n=caches.capacity()*sizeof(Response);for(auto& c:caches)n+=c.direct.bytes.capacity()+c.direct.offsets.capacity()*sizeof(uint32_t)+c.indirect.bytes.capacity()+c.indirect.offsets.capacity()*sizeof(uint32_t)+c.depends.capacity();return n;}
 size_t edgeBytes()const{size_t n=0;for(auto& r:rows)n+=r.size()*sizeof(Edge);for(auto& r:roots)n+=r.size()*sizeof(Edge);return n;}
 void invalidate(){ready=false;}
 bool bake(std::vector<Patch> patches,std::vector<Source> sources,Config c,uint64_t g,const Vis& visible){
  ready=false;stats={};caches.clear();rows.clear();roots.clear();cfg=c;
  if(c.maxNodes>2048||c.maxSources>64||c.maxRays>2000000||!visible||patches.empty()||patches.size()>c.maxNodes||patches.size()>65535||sources.empty()||sources.size()>c.maxSources||c.bounces<1||c.bounces>12||c.maxRays<1||!dltFinite(c.maxDistance)||!dltFinite(c.minDistance)||c.minDistance<=0||c.maxDistance<c.minDistance)return false;
  for(auto& x:patches)if(!sanePos(x.p)||!unit(x.n,x.n)||!dltFinite(x.area)||x.area<=0||x.area>1e5||!x.m.sane())return false;
  for(auto& x:sources)if(!sanePos(x.p)||!valid(x.flux,1e10)||(x.directional&&!unit(x.axis,x.axis)))return false;
  p=std::move(patches);s=std::move(sources);generation=g;
  try{
   rows.reserve(p.size());roots.reserve(s.size());caches.reserve(s.size());for(unsigned i=0;i<p.size();i++)rows.push_back(makeRow(p[i].p,&p[i].n,true,int(i),visible));
   for(auto& x:s)roots.push_back(makeRow(x.p,&x.axis,x.directional,-1,visible));
   for(unsigned i=0;i<s.size();i++)caches.push_back(compile(i));
   reaggregate();ready=true;return true;
  }catch(...){ready=false;return false;}
 }
 // Signed delta source update. Geometry, material and visibility fixed; no ray/traversal.
 bool updateSource(unsigned source,RGB flux,uint64_t g){
  if(!isReady(g)||source>=s.size()||!valid(flux,1e10))return false;
  RGB d=flux-s[source].flux;
  for(unsigned j=0;j<p.size();j++){
   result.direct[j]=result.direct[j]+d.mul(caches[source].direct.get(j));
   result.indirect[j]=result.indirect[j]+d.mul(caches[source].indirect.get(j))*double(cfg.bounces+1);
  }
  s[source].flux=flux;++stats.deltaSourceUpdates;
  // Canonical periodic rebase prevents accumulating numerical drift. 
  if(stats.deltaSourceUpdates%128==0)reaggregate();
  return true;
 }
 bool editMaterial(unsigned node,Material m,uint64_t g){
  if(!isReady(g)||node>=p.size()||!m.sane())return false;
  // A failed recompile invalidates the graph rather than exposing partial state.
  p[node].m=m;try{for(unsigned i=0;i<s.size();i++)if(caches[i].depends[node])caches[i]=compile(i);reaggregate();++stats.materialEdits;return true;}catch(...){ready=false;return false;}
 }
};
}

#pragma once
#include <retina.hpp>
#include <memory>
#include <mutex>
#include <atomic>
#include <numeric>
#include <set>
#include <fstream>
#include <array>
#include <cstring>
namespace meshret {
using retina::Vec;using retina::Color;using retina::Eye;
constexpr size_t maxTris=120000, maxInstances=8,leafSize=8;
constexpr double tie=1e-8;
inline bool bounded(Vec p){return retina::finite(p)&&fabs(p.x)<=100000&&fabs(p.y)<=100000&&fabs(p.z)<=100000;}
inline Vec mn(Vec a,Vec b){return{std::min(a.x,b.x),std::min(a.y,b.y),std::min(a.z,b.z)};}
inline Vec mx(Vec a,Vec b){return{std::max(a.x,b.x),std::max(a.y,b.y),std::max(a.z,b.z)};}
inline double c(Vec a,int k){return retina::coord(a,k);}
struct Triangle{
 Vec a,b,c;uint32_t primitive=0,surface=0;Color rgb{};uint16_t role=0,object=0;uint8_t flag=0;bool unresolved=false;
 std::array<float,6>uv{};
 Vec center()const{return(a+b+c)/3;}
};
struct Bounds{
 Vec lo{1e100,1e100,1e100},hi{-1e100,-1e100,-1e100};
 void point(Vec p){lo=mn(lo,p);hi=mx(hi,p);}
 void add(Bounds b){point(b.lo);point(b.hi);}
 Bounds moved(Vec d)const{return{lo+d,hi+d};}
};
inline Bounds bounds(const Triangle&t){Bounds b;b.point(t.a);b.point(t.b);b.point(t.c);return b;}
struct Hit{double distance=1e100;uint32_t primitive=0,surface=0;Vec normal{};Color rgb{};bool unresolved=false;};
// Round to a 10-nm depth bin before the stable ownership tie break. This
// total order avoids chaining pairwise epsilon ties (which is order-dependent).
inline bool better(Hit a,Hit b){if(!a.primitive)return false;if(!b.primitive)return true;auto x=llround(a.distance/tie),y=llround(b.distance/tie);return x==y?a.primitive<b.primitive:x<y;}
struct Count{uint64_t box=0,tri=0,leaves=0,instances=0;Count&operator+=(Count q){box+=q.box;tri+=q.tri;leaves+=q.leaves;instances+=q.instances;return *this;}};
inline bool boxRay(Bounds b,Vec o,Vec d,double limit,double&enter){
 double lo=retina::nearClip,hi=limit;
 for(int k=0;k<3;k++){
  double a=c(b.lo,k)-1e-9,z=c(b.hi,k)+1e-9,p=c(o,k),v=c(d,k);
  if(fabs(v)<1e-14){if(p<a||p>z)return false;continue;}
  double t=(a-p)/v,u=(z-p)/v;if(t>u)std::swap(t,u);lo=std::max(lo,t);hi=std::min(hi,u);if(lo>hi)return false;
 }enter=lo;return true;
}
// Watertight-style ray-axis permutation/shear, edge functions over the projected
// triangle. Near shared edges use explicit scale-relative inclusive tolerance;
// ambiguous equal-distance returns resolve by stable original primitive ID.
inline bool triangleRay(const Triangle&t,Vec o,Vec d,double limit,Hit&h){
 int kz=0;for(int i=1;i<3;i++)if(fabs(c(d,i))>fabs(c(d,kz)))kz=i;
 int kx=(kz+1)%3,ky=(kx+1)%3;if(c(d,kz)<0)std::swap(kx,ky);
 double sx=c(d,kx)/c(d,kz),sy=c(d,ky)/c(d,kz),sz=1/c(d,kz);
 Vec p=t.a-o,q=t.b-o,r=t.c-o;
 double ax=c(p,kx)-sx*c(p,kz),ay=c(p,ky)-sy*c(p,kz),
        bx=c(q,kx)-sx*c(q,kz),by=c(q,ky)-sy*c(q,kz),
        cx=c(r,kx)-sx*c(r,kz),cy=c(r,ky)-sy*c(r,kz);
 double u=cx*by-cy*bx,v=ax*cy-ay*cx,w=bx*ay-by*ax;
 double scale=std::max({fabs(u),fabs(v),fabs(w),1e-24}),eps=scale*1e-10;
 if(std::min({u,v,w})<-eps&&std::max({u,v,w})>eps)return false;
 double det=u+v+w;if(fabs(det)<1e-20)return false;
 double dist=(u*c(p,kz)+v*c(q,kz)+w*c(r,kz))*sz/det;
 if(!std::isfinite(dist)||dist<retina::nearClip||dist>limit)return false;
 Vec n=retina::cross(t.b-t.a,t.c-t.a).unit();if(n.dot(d)>0)n=n*-1;
 h={dist,t.primitive,t.surface,n,t.rgb,t.unresolved};return true;
}
class Mesh{
 struct Node{Bounds b;uint32_t left=0,right=0,start=0,count=0;};
 std::vector<Triangle> tris_;std::vector<uint32_t> order_;std::vector<Node>nodes_;uint32_t idMin_=UINT32_MAX,idMax_=0;
 uint32_t build(uint32_t a,uint32_t b){
  Node n;n.start=a;n.count=b-a;Bounds centers;for(uint32_t i=a;i<b;i++){auto&t=tris_[order_[i]];n.b.add(bounds(t));centers.point(t.center());}
  uint32_t id=nodes_.size();nodes_.push_back(n);if(b-a<=leafSize)return id;
  Vec extent=centers.hi-centers.lo;int axis=0;for(int i=1;i<3;i++)if(c(extent,i)>c(extent,axis))axis=i;
  std::sort(order_.begin()+a,order_.begin()+b,[&](uint32_t x,uint32_t y){double l=c(tris_[x].center(),axis),r=c(tris_[y].center(),axis);return l==r?tris_[x].primitive<tris_[y].primitive:l<r;});
  uint32_t m=a+(b-a)/2,l=build(a,m),r=build(m,b);nodes_[id].left=l;nodes_[id].right=r;nodes_[id].count=0;return id;
 }
public:
 explicit Mesh(std::vector<Triangle>t):tris_(std::move(t)){
  if(tris_.empty()||tris_.size()>maxTris)throw std::invalid_argument("mesh capacity");
  std::set<uint32_t> seen;for(auto p:tris_){if(!p.primitive||!p.surface||!seen.insert(p.primitive).second||!bounded(p.a)||!bounded(p.b)||!bounded(p.c)||retina::cross(p.b-p.a,p.c-p.a).norm()<1e-10)throw std::invalid_argument("triangle ownership/geometry");idMin_=std::min(idMin_,p.primitive);idMax_=std::max(idMax_,p.primitive);}
  order_.resize(tris_.size());std::iota(order_.begin(),order_.end(),0);nodes_.reserve(tris_.size()*2);build(0,order_.size());
 }
 const auto&triangles()const{return tris_;}Bounds box()const{return nodes_[0].b;}size_t nodeCount()const{return nodes_.size();}std::pair<uint32_t,uint32_t>idRange()const{return{idMin_,idMax_};}
 Hit nearest(Vec o,Vec d,double cap,Count&counts)const{
  struct Entry{uint32_t node;double enter;};std::array<Entry,128>stack{};size_t top=0;double t;Hit best;
  counts.box++;if(!boxRay(nodes_[0].b,o,d,cap,t))return best;stack[top++]={0,t};
  while(top){auto e=stack[--top];double limit=std::min(cap,best.distance+tie);if(e.enter>limit)continue;auto&n=nodes_[e.node];
   if(n.count){counts.leaves++;for(uint32_t j=n.start;j<n.start+n.count;j++){Hit hit;counts.tri++;if(triangleRay(tris_[order_[j]],o,d,limit,hit)&&better(hit,best)){best=hit;limit=std::min(cap,best.distance+tie);}}}
   else {Entry a{n.left,0},b{n.right,0};counts.box+=2;bool p=boxRay(nodes_[a.node].b,o,d,limit,a.enter),q=boxRay(nodes_[b.node].b,o,d,limit,b.enter);
    if(p&&q){if(a.enter>b.enter)std::swap(a,b);if(top+2>stack.size())throw std::runtime_error("BVH stack");stack[top++]=b;stack[top++]=a;}
    else if(p||q)stack[top++]=p?a:b;
   }
  }return best;
 }
};
struct Instance{std::shared_ptr<const Mesh> mesh;Vec offset;Bounds world;};
class Snapshot{
 uint64_t generation_;std::vector<Instance> instances_;bool rangeOnly_=true;
public:
 Snapshot(uint64_t g,std::vector<std::pair<std::shared_ptr<const Mesh>,Vec>> input):generation_(g){
  if(!g||input.empty()||input.size()>maxInstances)throw std::invalid_argument("generation/instances");
  size_t tris=0;
  // Every immutable BLAS validates internal unique ownership once. Disjoint
  // primitive-id ranges permit O(instance count²) publication without scanning
  // old static triangles. If ranges overlap, exact duplicate detection falls back.
  for(auto [m,d]:input){if(!m||!bounded(d)||!bounded(m->box().moved(d).lo)||!bounded(m->box().moved(d).hi))throw std::invalid_argument("instance");tris+=m->triangles().size();if(tris>maxTris)throw std::invalid_argument("snapshot primitive capacity");auto r=m->idRange();for(auto&i:instances_){auto q=i.mesh->idRange();if(r.first<=q.second&&q.first<=r.second)rangeOnly_=false;}instances_.push_back({m,d,m->box().moved(d)});}
  if(!rangeOnly_){std::set<uint32_t> ids;for(auto&m:instances_)for(auto&t:m.mesh->triangles())if(!ids.insert(t.primitive).second)throw std::invalid_argument("global primitive ownership");}
 }
 uint64_t generation()const{return generation_;}const auto&instances()const{return instances_;}bool rangeOwnership()const{return rangeOnly_;}
 Hit nearest(Vec o,Vec d,Count&stats,uint64_t expected)const{
  if(expected!=generation_)throw std::invalid_argument("stale generation");if(!bounded(o)||!retina::finite(d)||fabs(d.norm()-1)>1e-9)throw std::invalid_argument("ray direction");
  Hit best;for(auto&m:instances_){double x,cap=std::min(retina::maxRange,best.distance+tie);stats.instances++;stats.box++;if(!boxRay(m.world,o,d,cap,x))continue;
   auto h=m.mesh->nearest(o-m.offset,d,cap,stats);if(better(h,best))best=h;
  }return best;
 }
};
class Publisher{
 std::shared_ptr<const Snapshot> current_;mutable std::mutex writer_;
public:
 void publish(std::shared_ptr<const Snapshot>s){std::lock_guard<std::mutex> g(writer_);auto old=std::atomic_load_explicit(&current_,std::memory_order_acquire);if(!s||(old&&s->generation()<=old->generation()))throw std::invalid_argument("stale publish");std::atomic_store_explicit(&current_,std::move(s),std::memory_order_release);}
 std::shared_ptr<const Snapshot> read()const{return std::atomic_load_explicit(&current_,std::memory_order_acquire);}
};
inline retina::Sample sense(const Snapshot&s,Eye e,retina::Direction q,uint64_t gen,Count&counts){
 retina::Sample r;r.dir=q;auto hit=s.nearest(e.p,e.ray(q.x,q.y),counts,gen);
 if(!hit.primitive){r.flags=retina::RangeEmpty;r.rgb={45,57,68};return r;}
 r.flags=retina::FirstHit;r.first=hit.surface;r.firstMM=retina::mm(hit.distance);
 if(hit.unresolved){
  // Source optical boundary is known by the intersection. Its optical
  // transport is not qualified; do not reveal any surface behind it.
  r.flags|=retina::Transmitted|retina::LayerBudget;r.rgb={0,0,0};return r;
 }
 r.flags|=retina::ObservedOpaque;r.observed=hit.surface;r.observedMM=r.firstMM;
 double light=.58+.42*std::max(0.,hit.normal.dot(Vec{-.45,.8,-.35}.unit()));
 r.rgb={retina::byte(hit.rgb.r*light),retina::byte(hit.rgb.g*light),retina::byte(hit.rgb.b*light)};
 r.confidence=retina::byte(255.*(q.zone==0?1.:q.zone==1?.68:.40));return r;
}
inline retina::Frame observe(const Snapshot&s,Eye e,uint32_t tick,uint64_t gen,unsigned workers,Count*out=nullptr){
 if(gen!=s.generation())throw std::invalid_argument("stale observation generation");
 retina::Frame f(tick,e);const auto&q=retina::lattice();f.samples.resize(q.size());unsigned n=std::clamp(workers,1u,8u);std::array<Count,8> stats{};
 auto work=[&](unsigned i){for(size_t j=i;j<q.size();j+=n)f.samples[j]=sense(s,e,q[j],gen,stats[i]);};
 if(n==1)work(0);else{std::vector<std::thread> pool;for(unsigned i=1;i<n;i++)pool.emplace_back(work,i);work(0);for(auto&t:pool)t.join();}
 if(out)for(unsigned i=0;i<n;i++)*out+=stats[i];return f;
}
enum class Import{OpaqueOnly,Conservative};
inline uint16_t u16(const uint8_t*p){return uint16_t(p[0])|(uint16_t(p[1])<<8);}
inline uint32_t u32(const uint8_t*p){return uint32_t(p[0])|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);}
inline float f32(const uint8_t*p){auto u=u32(p);float f;static_assert(sizeof(float)==4&&std::numeric_limits<float>::is_iec559);std::memcpy(&f,&u,4);return f;}
struct Asset{int variant=0;uint32_t sourceCount=0,unknown=0;std::vector<Triangle>triangles;};
inline std::array<Asset,5> readShelters(const char*path,Import mode){
 std::ifstream in(path,std::ios::binary);uint8_t b[72];std::array<Asset,5> out;
 if(!in.read((char*)b,12)||memcmp(b,"SHEL04\0\0",8)||u32(b+8)!=5)throw std::invalid_argument("shelter header");
 constexpr uint32_t counts[]={5944,4648,7728,14779,1348};constexpr uint32_t slots[]={2,2,3,2,1};
 for(int v=0;v<5;v++){if(!in.read((char*)b,8)||u32(b)!=counts[v]||u32(b+4)!=slots[v])throw std::invalid_argument("shelter source geometry counts");
  auto &asset=out[v];asset.variant=v;asset.sourceCount=counts[v];
  for(uint32_t i=0;i<counts[v];i++){
   if(!in.read((char*)b,72))throw std::invalid_argument("shelter record length");
   uint16_t obj=u16(b),role=u16(b+2);int8_t slot=int8_t(b[4]);uint8_t flag=b[5];
   if(role>=16||obj>=320||slot<-1||slot>=int(slots[v])||flag>2||(flag==1&&slot<0)||b[9]||b[10]||b[11])throw std::invalid_argument("shelter record metadata");
   Triangle t;t.primitive=uint32_t((v+1)*100000+i+1);t.surface=uint32_t((v+1)*10000+obj+1);t.object=obj;t.role=role;t.flag=flag;t.rgb={b[6],b[7],b[8]};
   auto p=[&](int j){return Vec{f32(b+12+j*12),f32(b+16+j*12),f32(b+20+j*12)};};t.a=p(0);t.b=p(1);t.c=p(2);for(int j=0;j<6;j++)t.uv[j]=f32(b+48+j*4);
   if(!bounded(t.a)||!bounded(t.b)||!bounded(t.c)||retina::cross(t.b-t.a,t.c-t.a).norm()<1e-10)throw std::invalid_argument("shelter triangle");
   for(float u:t.uv)if(!std::isfinite(u))throw std::invalid_argument("shelter uv");
   t.unresolved=flag==2||role==3||role==5||role==14||role==1;asset.unknown+=t.unresolved;
   if(mode==Import::Conservative||!t.unresolved)asset.triangles.push_back(t);
  }
 }
 if(in.peek()!=EOF)throw std::invalid_argument("shelter tail");return out;
}
struct Fixture{std::shared_ptr<const Mesh> station,mutated,panel;Vec blockedOffset{0,0,-1.4},revealedOffset{2.35,0,-1.4};uint32_t target=10040,screen=900001;Eye eye{{.65,1.53,-2.9},{0,0,1}};};
inline Fixture fixture(const Asset&source){
 if(source.variant!=0)throw std::invalid_argument("fixture variant");Fixture f;auto a=source.triangles,b=a;std::vector<Triangle>p;
 for(auto&t:a)if(t.object==11){auto q=t;q.primitive=900000+uint32_t(p.size()+1);q.surface=f.screen;p.push_back(q);}
 for(auto&t:b)if(t.object==39){t.rgb={8,220,32};t.surface=800001;}
 if(p.size()!=108)throw std::invalid_argument("fixture source panel ownership");
 f.station=std::make_shared<const Mesh>(std::move(a));f.mutated=std::make_shared<const Mesh>(std::move(b));f.panel=std::make_shared<const Mesh>(std::move(p));return f;
}
}

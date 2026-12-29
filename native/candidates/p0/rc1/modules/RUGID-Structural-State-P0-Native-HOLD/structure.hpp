#pragma once
// Isolated, fictional modular-object support graph. No city assets admitted.
// Support scores are gameplay units, never measured building forces or strengths.
#include <array>
#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <limits>
#include <stdexcept>
#include <vector>
#include <algorithm>
#include <numeric>
#include <tuple>
#include <utility>
#include "park.hpp"

namespace rugid::structure {
constexpr size_t maxNodes=64,maxBonds=256,maxFaces=64;
constexpr float dtFixed=1.f/120.f;
constexpr float separationSlop=0.00035f;
inline bool finite(V p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z)&&std::abs(p.x)<1000&&std::abs(p.y)<1000&&std::abs(p.z)<1000;}
inline bool positive(float x,float bound){return std::isfinite(x)&&x>0&&x<=bound;}
inline uint64_t bit(unsigned i){return uint64_t(1)<<i;}
// IDs identify fictional game material roles. They are not stock optical page IDs.
struct TexMatRole {uint32_t id;const char* name;float wearFactor; V debugTint;};
inline constexpr TexMatRole roleTable[]={{10001,"test-module-rigid",1.f,{120,167,190}},{10002,"test-module-compliant",.8f,{230,164,86}},{10003,"test-module-finish",1.2f,{181,207,126}}};
inline const TexMatRole* role(uint32_t id){for(auto &r:roleTable)if(r.id==id)return &r;return nullptr;}
inline bool roleKnown(uint32_t id){return role(id)!=nullptr;}
// Explicit synthetic layer-interface wear response; not real N/mm data.
// Collision response remains the existing native RUGID law, not an invented
// second material impulse. Node mass/radius and every joint still required.
inline float interfaceWear(uint32_t child,uint32_t parent){return .5f*(role(child)->wearFactor+role(parent)->wearFactor);}

struct Node {
 uint32_t id,role,level;V rest;float massKg,radius,load;bool anchor;
};
struct Bond {
 uint32_t id,child,parent;float share,capacity,wearPerSecond;
};
struct Definition {
 std::vector<Node> nodes;std::vector<Bond> bonds;std::vector<Face3> staticFaces;
 std::vector<unsigned> ascending,descending;uint64_t hash=0;
 static void add(std::vector<uint8_t>&b,uint64_t q,unsigned width){for(unsigned i=0;i<width;i++)b.push_back(uint8_t(q>>(i*8)));}
 static void scalar(std::vector<uint8_t>&b,float q){uint32_t u;memcpy(&u,&q,4);add(b,u,4);}
 static void vec(std::vector<uint8_t>&b,V p){scalar(b,p.x);scalar(b,p.y);scalar(b,p.z);}
 static uint64_t digest(const std::vector<uint8_t>&b,size_t end){uint64_t h=14695981039346656037ull;for(size_t i=0;i<end;i++){h^=b[i];h*=1099511628211ull;}return h;}
 unsigned idx(uint32_t id)const{auto i=std::lower_bound(nodes.begin(),nodes.end(),id,[](auto&n,auto id){return n.id<id;});return i==nodes.end()||i->id!=id?unsigned(nodes.size()):unsigned(i-nodes.begin());}
 bool validate(){
   if(nodes.empty()||nodes.size()>maxNodes||bonds.size()>maxBonds||staticFaces.size()>maxFaces)return false;
   std::sort(nodes.begin(),nodes.end(),[](auto a,auto b){return a.id<b.id;});
   std::sort(bonds.begin(),bonds.end(),[](auto a,auto b){return a.id<b.id;});
   std::vector<uint8_t>wire;for(auto r:roleTable){add(wire,r.id,4);scalar(wire,r.wearFactor);}add(wire,nodes.size(),4);add(wire,bonds.size(),4);add(wire,staticFaces.size(),4);
   uint32_t last=0;
   for(auto n:nodes){
     if(!n.id||n.id<=last||!roleKnown(n.role)||!finite(n.rest)||!positive(n.massKg,1000)||n.massKg<.001f||!positive(n.radius,2)||n.radius<.01f||!positive(n.load,100)||n.level>=maxNodes||(n.anchor!=(n.level==0)))return false;
     last=n.id;add(wire,n.id,4);add(wire,n.role,4);add(wire,n.level,4);vec(wire,n.rest);scalar(wire,n.massKg);scalar(wire,n.radius);scalar(wire,n.load);add(wire,n.anchor,1);
   }
   last=0;std::vector<std::pair<uint32_t,uint32_t>> pairs;
   for(auto e:bonds){
     auto c=idx(e.child),p=idx(e.parent);
     if(!e.id||e.id<=last||c==nodes.size()||p==nodes.size()||nodes[c].anchor||nodes[c].level<=nodes[p].level||!positive(e.share,100)||!positive(e.capacity,1000)||!positive(e.wearPerSecond,100))return false;
     auto pair=std::pair<uint32_t,uint32_t>{e.child,e.parent};if(std::find(pairs.begin(),pairs.end(),pair)!=pairs.end())return false;pairs.push_back(pair);
     last=e.id;add(wire,e.id,4);add(wire,e.child,4);add(wire,e.parent,4);scalar(wire,e.share);scalar(wire,e.capacity);scalar(wire,e.wearPerSecond);
   }
   for(auto &f:staticFaces){
     if(!finite(f.a)||!finite(f.b)||!finite(f.c)||cross(f.b-f.a,f.c-f.a).dot(cross(f.b-f.a,f.c-f.a))<1.e-11f)return false;
     f.lo=low3(f.a,low3(f.b,f.c));f.hi=high3(f.a,high3(f.b,f.c));vec(wire,f.a);vec(wire,f.b);vec(wire,f.c);
   }
   ascending.resize(nodes.size());std::iota(ascending.begin(),ascending.end(),0);
   std::sort(ascending.begin(),ascending.end(),[&](auto a,auto b){return std::tie(nodes[a].level,nodes[a].id)<std::tie(nodes[b].level,nodes[b].id);});
   descending=ascending;std::reverse(descending.begin(),descending.end());
   uint64_t reachable=0;for(auto i:ascending){if(nodes[i].anchor)reachable|=bit(i);else for(auto e:bonds)if(e.child==nodes[i].id&&(reachable&bit(idx(e.parent))))reachable|=bit(i);}
   const uint64_t all=nodes.size()==64?~uint64_t(0):bit(nodes.size())-1;
   if(reachable!=all)return false;hash=digest(wire,wire.size());return true;
 }
};
struct Island {uint64_t mask=0;uint32_t id=0;V offset{},velocity{};};
struct State {uint64_t tick=0;std::vector<float>damage;std::vector<Island>islands;};
struct Stats {
 unsigned rooted=0,detached=0,broken=0,staticHits=0,pairHits=0,nativeContacts=0,nativePairImpulses=0,sweeps=0,pairTOIs=0,iterations=0;
 double rootedOwnLoad=0,anchorReaction=0,loadResidual=0,massKg=0,detachedMassKg=0,maxSeparationError=0,pairMomentumResidual=0,pairEnergyIncrease=0;
 std::array<double,maxBonds> transfer{};
};
class World {
 Definition d;State s;
 uint64_t allMask()const{return d.nodes.size()==64?~uint64_t(0):bit(d.nodes.size())-1;}
 uint64_t reachable(const State&x)const{
   uint64_t m=0;for(auto i:d.ascending){
     if(d.nodes[i].anchor){m|=bit(i);continue;}
     for(unsigned j=0;j<d.bonds.size();j++){auto &e=d.bonds[j];if(e.child==d.nodes[i].id&&x.damage[j]<1&&(m&bit(d.idx(e.parent)))){m|=bit(i);break;}}
   }return m;
 }
 std::vector<uint64_t> groups(const State&x,uint64_t disconnected)const{
   std::vector<uint64_t> out;while(disconnected){
     uint64_t g=disconnected&(~disconnected+1),old;
     do{old=g;for(unsigned j=0;j<d.bonds.size();j++)if(x.damage[j]<1){auto e=d.bonds[j];uint64_t a=bit(d.idx(e.child)),b=bit(d.idx(e.parent));if((disconnected&a)&&(disconnected&b)&&(g&(a|b)))g|=a|b;}}while(g!=old);
     out.push_back(g);disconnected&=~g;
   }return out;
 }
 float islandMass(uint64_t mask)const{double m=0;for(unsigned i=0;i<d.nodes.size();i++)if(mask&bit(i))m+=d.nodes[i].massKg;return float(m);}
 uint32_t firstID(uint64_t mask)const{for(unsigned i=0;i<d.nodes.size();i++)if(mask&bit(i))return d.nodes[i].id;return 0;}
 V nodeCentre(const Island&is,unsigned k)const{return d.nodes[k].rest+is.offset;}
 // Topological load flow: fixed roots only; detached island bonds retain
 // relative cohesion but no longer carry static support reactions.
 Stats flow(const State&x,const std::vector<float>&external)const{
   Stats st;auto m=reachable(x);std::array<double,maxNodes> demand{};
   for(unsigned i=0;i<d.nodes.size();i++){
     auto n=d.nodes[i];st.massKg+=n.massKg;
     if(m&bit(i)){st.rooted++;demand[i]=double(n.load)+external[i];st.rootedOwnLoad+=demand[i];}
     else{st.detached++;st.detachedMassKg+=n.massKg;}
   }
   for(unsigned i:d.descending){
     if(!(m&bit(i)))continue;if(d.nodes[i].anchor){st.anchorReaction+=demand[i];continue;}
     double denom=0;
     for(unsigned j=0;j<d.bonds.size();j++){auto e=d.bonds[j];if(e.child==d.nodes[i].id&&x.damage[j]<1&&(m&bit(d.idx(e.parent))))denom+=e.share;}
     if(denom<=0)throw std::logic_error("rooted node missing support");
     for(unsigned j=0;j<d.bonds.size();j++){auto e=d.bonds[j];if(e.child==d.nodes[i].id&&x.damage[j]<1&&(m&bit(d.idx(e.parent)))){
        const double q=demand[i]*e.share/denom;st.transfer[j]=q;demand[d.idx(e.parent)]+=q;
     }}
   }
   st.loadResidual=std::abs(st.anchorReaction-st.rootedOwnLoad);for(float f:x.damage)st.broken+=f>=1;
   return st;
 }
 bool synchronizeIslands(State&x)const{
   uint64_t m=reachable(x);auto parts=groups(x,allMask()&~m);
   // Released groups cannot reattach; the graph only progresses monotonically.
   for(auto old:x.islands)if(std::find(parts.begin(),parts.end(),old.mask)==parts.end())return false;
   std::vector<Island> next;for(auto g:parts){auto old=std::find_if(x.islands.begin(),x.islands.end(),[&](auto a){return a.mask==g;});
     if(old!=x.islands.end())next.push_back(*old);else next.push_back({g,firstID(g),{},{}});
   }x.islands=std::move(next);return true;
 }
 struct Hit{float t=2;int kind=0,a=-1,b=-1,na=-1,nb=-1,face=-1;V normal{};};
 bool collisions(State &x,Stats &st)const{
   // Translation-only rigid island: per-member true authored spherical support,
   // generic bench triangle contacts and relative native sphere CCD. No real venue geometry.
   for(auto &a:x.islands)a.velocity.y-=9.80665f*dtFixed;
   float remain=dtFixed;
   for(unsigned pass=0;remain>1.e-7f&&pass<256;pass++){
     ++st.iterations;
     Hit hit;
     for(unsigned a=0;a<x.islands.size();a++){
       auto &A=x.islands[a];
       for(unsigned i=0;i<d.nodes.size();i++)if(A.mask&bit(i)){
         V p=nodeCentre(A,i),q=p+A.velocity*remain;float r=d.nodes[i].radius;
         for(unsigned f=0;f<d.staticFaces.size();f++){
           float t,depth;V n{};++st.sweeps;
           if(d.staticFaces[f].sweep(p,q,r,t,n,depth)&&t<hit.t&&n.dot(A.velocity)<-.0001f)hit={t,1,int(a),-1,int(i),-1,int(f),n};
         }
         for(unsigned b=a+1;b<x.islands.size();b++){
           auto &B=x.islands[b];
           for(unsigned j=0;j<d.nodes.size();j++)if(B.mask&bit(j)){
             V p0=p-nodeCentre(B,j),p1=p0+(A.velocity-B.velocity)*remain,n{};++st.pairTOIs;
             float t=teef_rugid_pair_toi(p0,p1,r,d.nodes[j].radius,&n);
             if(t<=1&&t<hit.t&&n.dot(A.velocity-B.velocity)<-.0001f)hit={t,2,int(a),int(b),int(i),int(j),-1,n};
           }
         }
       }
     }
     if(!hit.kind){for(auto&a:x.islands)a.offset=a.offset+a.velocity*remain;remain=0;break;}
     float elapsed=std::clamp(hit.t,0.f,1.f)*remain;
     for(auto&a:x.islands)a.offset=a.offset+a.velocity*elapsed;
     auto&A=x.islands[hit.a];V n=hit.normal.normal();if(n.dot(n)<.9f)return false;
     if(hit.kind==1){
       ++st.staticHits;
       auto &F=d.staticFaces[hit.face];auto p=nodeCentre(A,hit.na),closest=F.closest(p);auto radius=d.nodes[hit.na].radius;
       // Let the actual native tangent-plane contact determine response. Feed
       // a small crossing witness at the actual swept contact plane;
       // the original Face3 TOI, not the witness, owns position.
       Body body{};body.massKg=islandMass(A.mask);body.p=closest+n*(radius-.002f);body.v=A.velocity;
       V start=closest+n*(radius+.002f);
       float prior=body.v.dot(n);
       if(!contact(&body,start,closest,n,radius))return false;
       ++st.nativeContacts;
       // Stable resting threshold: suppress restitution only for already very
       // slow contact; never amplify the native response.
       A.velocity=body.v;if(prior>-.22f)A.velocity=A.velocity-n*A.velocity.dot(n);
       const float distance=(p-closest).dot(n);A.offset=A.offset+n*(std::max(0.f,radius-distance)+separationSlop);
     }else{
       ++st.pairHits;auto&B=x.islands[hit.b];float ma=islandMass(A.mask),mb=islandMass(B.mask);
       V before=A.velocity*ma+B.velocity*mb;double energy=.5*ma*A.velocity.dot(A.velocity)+.5*mb*B.velocity.dot(B.velocity);
       V j{};float jn=teef_rugid_pair_response(n,A.velocity-B.velocity,ma,mb,&j);if(jn<=0||!finite(j))return false;
       ++st.nativePairImpulses;A.velocity=A.velocity+j/ma;B.velocity=B.velocity-j/mb;
       auto after=A.velocity*ma+B.velocity*mb;double e2=.5*ma*A.velocity.dot(A.velocity)+.5*mb*B.velocity.dot(B.velocity);
       st.pairMomentumResidual=std::max(st.pairMomentumResidual,double((before-after).length()));st.pairEnergyIncrease=std::max(st.pairEnergyIncrease,e2-energy);
       V delta=nodeCentre(A,hit.na)-nodeCentre(B,hit.nb);float gap=d.nodes[hit.na].radius+d.nodes[hit.nb].radius-delta.dot(n);
       float w=(1.f/ma)/(1.f/ma+1.f/mb);const float correction=std::max(0.f,gap)+separationSlop;
       A.offset=A.offset+n*(correction*w);B.offset=B.offset-n*(correction*(1.f-w));
     }
     remain-=elapsed;
   }
   if(remain>1.e-7f)return false;
   // Postcondition: reject unreconciled intersections, rather than teleporting.
   for(unsigned a=0;a<x.islands.size();a++){
     auto&A=x.islands[a];if(!finite(A.offset)||!finite(A.velocity))return false;
     for(unsigned i=0;i<d.nodes.size();i++)if(A.mask&bit(i)){
       V p=nodeCentre(A,i);float r=d.nodes[i].radius;
       for(auto&f:d.staticFaces)if(f.near(p,p,r)){float pen=r-(p-f.closest(p)).length();st.maxSeparationError=std::max(st.maxSeparationError,double(std::max(0.f,pen)));}
       for(unsigned b=a+1;b<x.islands.size();b++)for(unsigned j=0;j<d.nodes.size();j++)if(x.islands[b].mask&bit(j)){
         float pen=r+d.nodes[j].radius-(p-nodeCentre(x.islands[b],j)).length();st.maxSeparationError=std::max(st.maxSeparationError,double(std::max(0.f,pen)));
       }
     }
   }
   return st.maxSeparationError<.001;
 }
public:
 explicit World(Definition source):d(std::move(source)){if(!d.validate())throw std::invalid_argument("invalid fictional support metadata");s.damage.assign(d.bonds.size(),0);}
 const Definition&definition()const{return d;}
 const State&state()const{return s;}
 V position(uint32_t id)const{unsigned i=d.idx(id);if(i==d.nodes.size())throw std::out_of_range("node");for(auto is:s.islands)if(is.mask&bit(i))return nodeCentre(is,i);return d.nodes[i].rest;}
 // Inputs are authored fictional support scores, not real loads or attack events.
 bool tick(const std::vector<float>&external,Stats &out) {
   if(external.size()!=d.nodes.size()||s.tick==std::numeric_limits<uint64_t>::max())return false;
   for(auto v:external)if(!std::isfinite(v)||v<0||v>100)return false;
   State next=s;auto old=flow(next,external);
   for(unsigned j=0;j<d.bonds.size();j++)if(next.damage[j]<1){
     auto e=d.bonds[j];double excess=std::max(0.,old.transfer[j]/e.capacity-1.);
     next.damage[j]=std::min(1.f,float(next.damage[j]+excess*e.wearPerSecond*interfaceWear(d.nodes[d.idx(e.child)].role,d.nodes[d.idx(e.parent)].role)*dtFixed));
   }
   if(!synchronizeIslands(next))return false;
   Stats stats=flow(next,external);
   if(stats.loadResidual>1e-8||!collisions(next,stats))return false;
   next.tick++;s=std::move(next);out=stats;return true;
 }
 bool impulse(uint32_t islandID,V j){
   if(!finite(j))return false;for(auto&g:s.islands)if(g.id==islandID){V v=g.velocity+j/islandMass(g.mask);if(!finite(v)||v.length()>30)return false;g.velocity=v;return true;}return false;
 }
 std::vector<uint8_t> snapshot()const{
   using D=Definition;std::vector<uint8_t>b{'R','S','G','1'};D::add(b,d.hash,8);D::add(b,s.tick,8);
   unsigned count=0;for(auto x:s.damage)count+=x>0;D::add(b,count,2);D::add(b,s.islands.size(),2);
   for(unsigned i=0;i<s.damage.size();i++)if(s.damage[i]>0){D::add(b,d.bonds[i].id,4);D::scalar(b,s.damage[i]);}
   for(auto i:s.islands){D::add(b,i.id,4);D::add(b,i.mask,8);D::vec(b,i.offset);D::vec(b,i.velocity);}
   D::add(b,D::digest(b,b.size()),8);return b;
 }
 bool restore(const std::vector<uint8_t>&b){
   using D=Definition;if(b.size()<32||b.size()>32+maxBonds*8+maxNodes*36||memcmp(b.data(),"RSG1",4))return false;
   size_t q=4;auto read=[&](unsigned w,uint64_t&v){if(q>b.size()||w>b.size()-q)return false;v=0;for(unsigned i=0;i<w;i++)v|=uint64_t(b[q++])<<(8*i);return true;};
   uint64_t tag,tick,nb,ng;if(!read(8,tag)||tag!=d.hash||!read(8,tick)||!read(2,nb)||!read(2,ng)||nb>d.bonds.size()||ng>d.nodes.size()||b.size()!=32+nb*8+ng*36)return false;
   auto f32=[&](float&x){uint64_t z;if(!read(4,z))return false;uint32_t u=z;memcpy(&x,&u,4);return std::isfinite(x);};
   auto vec=[&](V&x){return f32(x.x)&&f32(x.y)&&f32(x.z)&&finite(x);};
   State next;next.tick=tick;next.damage.assign(d.bonds.size(),0);uint32_t last=0;
   for(unsigned i=0;i<nb;i++){uint64_t id;float x;if(!read(4,id)||id<=last||!f32(x)||x<=0||x>1)return false;auto it=std::lower_bound(d.bonds.begin(),d.bonds.end(),id,[](auto e,auto k){return e.id<k;});if(it==d.bonds.end()||it->id!=id)return false;next.damage[it-d.bonds.begin()]=x;last=id;}
   last=0;uint64_t used=0;for(unsigned i=0;i<ng;i++){uint64_t id,mask;Island g{};if(!read(4,id)||!read(8,mask)||!mask||id<=last||(mask&~allMask())||(mask&used)||firstID(mask)!=id||!vec(g.offset)||!vec(g.velocity)||g.velocity.length()>100)return false;g.id=uint32_t(id);g.mask=mask;used|=mask;last=id;next.islands.push_back(g);}
   uint64_t check;if(!read(8,check)||q!=b.size()||check!=D::digest(b,b.size()-8))return false;
   auto expected=groups(next,allMask()&~reachable(next));std::vector<uint64_t> got;for(auto i:next.islands)got.push_back(i.mask);if(expected!=got)return false;
   // Serialized states must be in physical domain and geometrically admissible.
   for(unsigned a=0;a<next.islands.size();a++)for(unsigned i=0;i<d.nodes.size();i++)if(next.islands[a].mask&bit(i)){
     V p=nodeCentre(next.islands[a],i);float r=d.nodes[i].radius;
     for(auto&f:d.staticFaces)if(f.near(p,p,r)&&r-(p-f.closest(p)).length()>.001f)return false;
     for(unsigned j=a+1;j<next.islands.size();j++)for(unsigned k=0;k<d.nodes.size();k++)if(next.islands[j].mask&bit(k))
       if(r+d.nodes[k].radius-(p-nodeCentre(next.islands[j],k)).length()>.001f)return false;
   }
   s=std::move(next);return true;
 }
};
}

#pragma once
#include "luminar_transport.hpp"
#include <array>
#include <vector>
namespace teef_transport_scene {
using teef_transport::Vec;
inline Vec to(V v){return {v.x,v.y,v.z};}
inline V from(Vec v){return {float(v.x),float(v.y),float(v.z)};}

struct Occluder {
 V foot{};
 float radius=.4f, height=1.8f;
 // Clip to the cylinder's vertical interval first; then test the closest
 // horizontal point. Endpoints are deliberately not occluded by themselves.
 bool blocks(V a,V b) const {
   V d=b-a;float lo=.012f,hi=.988f;
   if(fabsf(d.y)<.00001f){
     if(a.y<foot.y||a.y>foot.y+height)return false;
   }else{
     const float x=(foot.y-a.y)/d.y,y=(foot.y+height-a.y)/d.y;
     lo=max(lo,min(x,y));hi=min(hi,max(x,y));
     if(lo>hi)return false;
   }
   float d2=d.x*d.x+d.z*d.z;
   const float u=d2>.000001f?clamp(((foot.x-a.x)*d.x+(foot.z-a.z)*d.z)/d2,lo,hi):lo;
   return sq(a.x+u*d.x-foot.x)+sq(a.z+u*d.z-foot.z)<sq(radius);
 }
};
struct Blockers {
 static constexpr size_t maxCount=32;
 std::array<Occluder,maxCount> list{};
 size_t count=0;
 size_t overflow=0;
 void add(const Occluder& c){if(count<list.size())list[count++]=c;else ++overflow;}
 bool operator()(const teef_transport::FirstLeg& leg) const {
   const V a=from(leg.from),b=from(leg.to);
   for(size_t i=0;i<count;++i)if(list[i].blocks(a,b))return true;
   return false;
 }
};

class PatchField {
public:
 static constexpr int stride=4, side=9, half=16;
 static constexpr size_t maxNodes=side*side+32, maxLamps=8;
 static constexpr int tileStep=16;
 struct Sample {V direct{}, bounced{};float coverage=0;};
 unsigned builds=0;
 bool admitted=false;
 int groundNodes=0, facadeNodes=0, lightCount=0;
 teef_transport::Graph field;
 teef_transport::Result live;
 std::vector<teef_transport::Node> nodes;
 bool prepare(const Park& w,V centre){
   const int nextX=int(floorf((centre.x+tileStep*.5f)/tileStep))*tileStep;
   const int nextZ=int(floorf((centre.z+tileStep*.5f)/tileStep))*tileStep;
   if(world==&w&&nextX==ox&&nextZ==oz)return admitted;
   world=&w;ox=nextX;oz=nextZ;
   ++builds; admitted=false; groundNodes=facadeNodes=lightCount=0;
   nodes.clear();grid.fill(-1);
   for(int z=0;z<side;z++)for(int x=0;x<side;x++){
     const int wx=ox-half+x*stride,wz=oz-half+z*stride;
     if(wx<1||wx>=MW-1||wz<1||wz>=MH-1||w.solid[cell(wx,wz)]==1)continue;
     V n=V{w.base(wx-1,wz)-w.base(wx+1,wz),2,w.base(wx,wz-1)-w.base(wx,wz+1)}.normal();
     const int m=w.mat(wx,wz);
     // Diffuse reflectance proxy. The actual game texture remains unmodified
     // and is shaded downstream; this is only the bounce material.
     const V rho=m==2?V{.13,.22,.12}:m==6?V{.10,.14,.20}:m==0?V{.20,.21,.23}:V{.33,.31,.27};
     grid[z*side+x]=int(nodes.size());
     nodes.push_back({to({float(wx),w.base(wx,wz)+.12f,float(wz)}),to(n),to(rho),double(stride*stride)});
   }
   groundNodes=int(nodes.size());
   struct Surface{float distance;teef_transport::Node node;};
   std::vector<Surface> patches;
   for(const auto& b:w.buildings){
     if((b.mid-V{float(ox),0,float(oz)}).span()>b.radius+half+5||!(b.type==0||b.type==5))continue;
     for(size_t i=1;i<b.edge.size();++i){
       const V a=b.edge[i-1],d=b.edge[i]-a;
       float len=d.span();if(len<1.f)continue;
       const V tangent=d/len;
       V normal=tangent.side();
       if(normal.dot(a+d*.5f-b.mid)<0)normal=normal*-1.f;
       const int pieces=max(1,int(ceilf(len/4.f)));
       for(int n=0;n<pieces;++n){
         V p=a+d*((n+.5f)/pieces);
         float distance=max(fabsf(p.x-ox),fabsf(p.z-oz));if(distance>half+3)continue;
         p=p+normal*.55f;p.y=b.floor+min(2.f,b.tall*.5f);
         if(w.solid[cell(p)]==1)p=p+normal*.65f;
         if(w.solid[cell(p)]==1||p.y<w.base(p.x,p.z)+.2f)continue;
         const V tint=b.type==5?V{.40,.34,.28}:V{.36,.33,.31};
         patches.push_back({distance,{to(p),to(normal),to(tint),double(len/pieces*min(b.tall,4.f))}});
       }
     }
   }
   std::stable_sort(patches.begin(),patches.end(),[](const Surface&a,const Surface&b){return a.distance<b.distance;});
   for(const auto& p:patches){if(facadeNodes==32)break;nodes.push_back(p.node);++facadeNodes;}
   if(nodes.empty())return false;
   struct Lamp{float d2;int id;teef_transport::Emitter source;};
   std::vector<Lamp> candidates;
   for(int bz=max(0,(oz-37)/32);bz<=min(MH/32-1,(oz+37)/32);bz++)
    for(int bx=max(0,(ox-37)/32);bx<=min(MW/32-1,(ox+37)/32);bx++)
     for(int i:w.bins[bz*(MW/32)+bx]){
       const Prop& p=w.props[i];
       if(p.k!=1)continue;
       const auto lamp=teef_luminar::Projection::parse(w,p);
       const float dist=sq(lamp.source.x-ox)+sq(lamp.source.z-oz);
       if(dist>sq(34.f))continue;
       candidates.push_back({dist,i,{to(lamp.source),{360.,260.,151.}}});
     }
   std::sort(candidates.begin(),candidates.end(),[](const Lamp&a,const Lamp&b){return a.d2!=b.d2?a.d2<b.d2:a.id<b.id;});
   std::vector<teef_transport::Emitter> emitters;
   for(const auto& c:candidates){if(emitters.size()==maxLamps)break;emitters.push_back(c.source);}
   lightCount=int(emitters.size());
   if(emitters.empty())return false;
   teef_transport::Config cfg{};
   cfg.threshold=.004;cfg.minDistance=.75;cfg.maxDistance=19.;cfg.maxBounces=8;
   cfg.maxRays=24000;cfg.maxPaths=24000;
   admitted=field.bake(nodes,emitters,cfg,[&](Vec a,Vec b){return !teef_luminar::shadow(w,from(a),from(b));});
   // Insist on convergence at the declared threshold. If the depth or
   // path budget cannot complete a tile, the renderer uses its old layer.
   return admitted=admitted&&!field.stats().depthCut&&!field.stats().pathCut;
 }
 void evaluate(const Blockers& occlude){if(admitted)field.solveInto(live,occlude);}
 Sample ground(float x,float z) const {
   if(!admitted||live.direct.size()!=nodes.size())return {};
   const float q=(x-(ox-half))/stride,k=(z-(oz-half))/stride;
   if(q<0||k<0||q>=side-1||k>=side-1)return {};
   int ix=int(q),iz=int(k);
   const float fx=q-ix,fz=k-iz;
   Sample out;float sum=0;
   for(int j=0;j<2;j++)for(int i=0;i<2;i++){
      int node=grid[(iz+j)*side+ix+i];if(node<0)continue;
      const float weight=(i?fx:1-fx)*(j?fz:1-fz);
      const float a=weight/float(nodes[size_t(node)].area);
      out.direct=out.direct+from(live.direct[size_t(node)])*a;
      out.bounced=out.bounced+from(live.reflected[size_t(node)])*a;
      sum+=weight;
   }
   if(sum<.10f)return {};
   out.direct=out.direct/sum;out.bounced=out.bounced/sum;
   const float edge=float(half)-max(fabsf(x-ox),fabsf(z-oz));
   out.coverage=clamp(edge/(2*stride))*min(1.f,2.f*sum);
   return out;
 }
 Sample facade(V p,V normal) const {
   if(!admitted||live.direct.size()!=nodes.size())return {};
   int best=-1;float bestD=sq(3.6f);
   for(size_t i=size_t(groundNodes);i<nodes.size();++i){
      if(from(nodes[i].normal).dot(normal)<.65f)continue;
      const V d=from(nodes[i].position)-p;
      const float span=d.dot(d);
      if(span<bestD){bestD=span;best=int(i);}
   }
   if(best<0)return {};
   const size_t i=size_t(best);
   const float a=1.f/float(nodes[i].area);
   return {from(live.direct[i])*a,from(live.reflected[i])*a,
           clamp((float(half)-max(fabsf(p.x-ox),fabsf(p.z-oz)))/8.f)*clamp(1.f-sqrtf(bestD)/3.6f)};
 }
private:
 const Park* world=nullptr;
 int ox=0,oz=0;
 std::array<int,side*side> grid{};
};
}

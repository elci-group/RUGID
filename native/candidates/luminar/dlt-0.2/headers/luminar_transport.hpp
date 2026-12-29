#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <functional>
#include <limits>
#include <vector>

namespace teef_transport {
inline constexpr double Pi=3.14159265358979323846;
inline bool finiteBits(double a){
   static_assert(sizeof(double)==8&&std::numeric_limits<double>::is_iec559);
   uint64_t u=0;std::memcpy(&u,&a,sizeof(a));
   return ((u>>52)&2047u)!=2047u;
}
struct Vec {
 double x=0,y=0,z=0;
 Vec operator+(Vec a)const{return {x+a.x,y+a.y,z+a.z};}
 Vec operator-(Vec a)const{return {x-a.x,y-a.y,z-a.z};}
 Vec operator*(double a)const{return {x*a,y*a,z*a};}
 double dot(Vec a)const{return x*a.x+y*a.y+z*a.z;}
 double peak()const{return std::max({x,y,z});}
 Vec modulation(Vec a)const{return {x*a.x,y*a.y,z*a.z};}
};
struct Node {Vec position,normal,reflectance;double area=1;};
struct Emitter {Vec position,flux;};
struct Config {
 double threshold=.001,minDistance=.50,maxDistance=38;
 unsigned maxBounces=5;
 unsigned maxRays=16000,maxPaths=24000;
};
struct FirstLeg {
 unsigned source=0,receiver=0;
 Vec from,to,flux;
 unsigned pathBegin=0,pathEnd=0;
};
struct Path {
 unsigned receiver=0,order=0,parent=0;
 Vec flux;
};
inline constexpr unsigned root_parent=std::numeric_limits<unsigned>::max();
struct BakeStats {
 unsigned rays=0,staticBlocked=0,pathCount=0,rootCount=0,depthReached=0;
 unsigned belowThreshold=0,depthCut=0,pathCut=0;
 bool invalidInput=false,rayLimit=false;
 Vec prunedFlux{}; // Sum of omitted incoming edges, not an upper bound on all descendants.
};
struct Result {
 std::vector<Vec> direct,reflected;
 std::array<Vec,17> byOrder{};
 unsigned activeRoots=0,blockedRoots=0,activePaths=0,rejectedPaths=0;
};

class Graph {
public:
 static constexpr unsigned MaxNodes=256,MaxSources=64,MaxRays=65536,MaxPaths=262144,MaxBounces=16;
 using Visibility=std::function<bool(Vec,Vec)>;
 using Blocker=std::function<bool(const FirstLeg&)>;
 bool ready()const {return ready_;}
 const auto& roots()const{return roots_;}
 const auto& paths()const{return paths_;}
 const BakeStats& stats()const{return stats_;}

 bool bake(const std::vector<Node>& nodes,const std::vector<Emitter>& lights,Config c,const Visibility& visible){
   ready_=false;stats_={};n_=0;roots_.clear();paths_.clear();
   if(!visible||nodes.size()>MaxNodes||lights.size()>MaxSources||
      !bounded(c.threshold,1e12)||c.threshold<=0||
      !bounded(c.minDistance,1e6)||c.minDistance<=0||
      !bounded(c.maxDistance,1e6)||c.maxDistance<c.minDistance||
      c.maxBounces>MaxBounces||!c.maxRays||c.maxRays>MaxRays||c.maxPaths>MaxPaths){
     stats_.invalidInput=true;return false;
   }
   n_=unsigned(nodes.size());
   std::vector<Node> normalized=nodes;
   for(auto& n:normalized){
      if(!bounded(n.position,1e6)||!bounded(n.normal,1e6)||!material(n.reflectance)||
         !bounded(n.area,1e8)||n.area<=0){
        stats_.invalidInput=true;return false;
      }
      const double len=std::sqrt(n.normal.dot(n.normal));
      if(len<1e-8){stats_.invalidInput=true;return false;}
      n.normal=n.normal*(1/len);
   }
   for(const auto&e:lights)if(!bounded(e.position,1e6)||!nonneg(e.flux,1e12)){
      stats_.invalidInput=true;return false;
   }

   // A discrete form-factor estimate may sum above one where wide patches
   // overlap in angular space. Renormalize that row conservatively only.
   auto row=[&](Vec at,const Vec* normal,unsigned skip){
      std::vector<Edge> out;double total=0;
      for(unsigned i=0;i<normalized.size();i++){
        if(i==skip)continue;
        const auto& to=normalized[i];const Vec delta=to.position-at;
        const double d2=delta.dot(delta);
        if(d2<1e-12||d2>c.maxDistance*c.maxDistance)continue;
        const Vec direction=delta*(1/std::sqrt(d2));
        const double receive=std::max(0.0,to.normal.dot(direction*(-1)));
        const double emit=normal?std::max(0.0,normal->dot(direction)):1;
        if(receive*emit<1e-12)continue;
        const double denom=(normal?Pi:4*Pi)*std::max(d2,c.minDistance*c.minDistance);
        const double fraction=std::min(1.0,to.area*receive*emit/denom);
        total+=fraction; // A blocked share is lost, not donated to a clear route.
        if(stats_.rays>=c.maxRays){stats_.rayLimit=true;break;}
        ++stats_.rays;
        if(!visible(at,to.position)){++stats_.staticBlocked;continue;}
        out.push_back({i,fraction});
      }
      for(auto& e:out)e.share/=std::max(1.0,total);
      return out;
   };
   std::vector<std::vector<Edge>> transfer;
   if(c.maxBounces){
     transfer.reserve(normalized.size());
     for(unsigned i=0;i<normalized.size();i++){
       const auto& n=normalized[i];
       transfer.push_back(n.reflectance.peak()>0?row(n.position,&n.normal,i):std::vector<Edge>{});
       if(stats_.rayLimit)return false;
     }
   }
   for(unsigned emit=0;emit<lights.size();emit++){
     const auto& e=lights[emit];
     if(e.flux.peak()==0)continue;
     for(auto edge:row(e.position,nullptr,root_parent)){
       Vec f=e.flux*edge.share;
       if(f.peak()<c.threshold){prune(f,stats_.belowThreshold);continue;}
       roots_.push_back({emit,edge.receiver,e.position,normalized[edge.receiver].position,f,0,0});
     }
     if(stats_.rayLimit){roots_.clear();return false;}
   }
   for(auto& r:roots_){
     r.pathBegin=unsigned(paths_.size());
     if(c.maxBounces)propagate(normalized,transfer,c,r.receiver,r.flux,1,root_parent);
     r.pathEnd=unsigned(paths_.size());
   }
   stats_.rootCount=unsigned(roots_.size());stats_.pathCount=unsigned(paths_.size());ready_=true;
   return true;
 }

 void solveInto(Result& out,const Blocker& blocked={})const{
   out.direct.assign(ready_?n_:0,{});out.reflected.assign(ready_?n_:0,{});
   out.byOrder={};out.activeRoots=out.blockedRoots=out.activePaths=out.rejectedPaths=0;
   if(!ready_)return;
   for(const auto& r:roots_) {
     if(blocked&&blocked(r)){
       ++out.blockedRoots;out.rejectedPaths+=r.pathEnd-r.pathBegin;continue;
     }
     ++out.activeRoots;
     out.direct[r.receiver]=out.direct[r.receiver]+r.flux;
     out.byOrder[0]=out.byOrder[0]+r.flux;
     for(unsigned i=r.pathBegin;i<r.pathEnd;i++){
       const auto& p=paths_[i];
       out.reflected[p.receiver]=out.reflected[p.receiver]+p.flux;
       out.byOrder[p.order]=out.byOrder[p.order]+p.flux;
       ++out.activePaths;
     }
   }
 }
 Result solve(const Blocker& blocked={})const{Result r;solveInto(r,blocked);return r;}

private:
 struct Edge{unsigned receiver;double share;};
 bool ready_=false;unsigned n_=0;
 BakeStats stats_{};
 std::vector<FirstLeg> roots_;
 std::vector<Path> paths_;

 // Some production callers use -ffast-math, which can optimize isfinite away.
 static bool bounded(double a,double magnitude){
   return finiteBits(a)&&a>=-magnitude&&a<=magnitude;
 }
 static bool bounded(Vec a,double m){return bounded(a.x,m)&&bounded(a.y,m)&&bounded(a.z,m);}
 static bool nonneg(Vec a,double m){return bounded(a,m)&&std::min({a.x,a.y,a.z})>=0;}
 static bool material(Vec a){return nonneg(a,1);}
 void prune(Vec flux,unsigned& count){++count;stats_.prunedFlux=stats_.prunedFlux+flux;}
 void propagate(const std::vector<Node>&n,const std::vector<std::vector<Edge>>& e,const Config& c,
                unsigned receiver,Vec incident,unsigned order,unsigned parent){
    const Vec bounce=incident.modulation(n[receiver].reflectance);
    for(const auto& dest:e[receiver]){
      const Vec f=bounce*dest.share;
      if(f.peak()==0)continue;
      if(f.peak()<c.threshold){prune(f,stats_.belowThreshold);continue;}
      if(order>c.maxBounces){prune(f,stats_.depthCut);continue;}
      if(paths_.size()>=c.maxPaths){prune(f,stats_.pathCut);continue;}
      const unsigned current=unsigned(paths_.size());
      paths_.push_back({dest.receiver,order,parent,f});
      stats_.depthReached=std::max(stats_.depthReached,order);
      propagate(n,e,c,dest.receiver,f,order+1,current);
    }
 }
};

// Conservative fixed-trajectory evaluation uses a known baked knot; runtime
// interpolation across a visibility change is intentionally not inferred.
inline unsigned nearestKnot(double phase,unsigned count){
 if(count<=1)return 0;
 if(!finiteBits(phase)||phase<0)phase=0;
 phase=std::min(1.0,phase);
 return unsigned(phase*(count-1)+.5);
}

class Trajectory {
public:
 static constexpr unsigned MaxKnots=33;
 bool bake(const std::vector<Node>& nodes,const std::vector<std::vector<Emitter>>& knots,
           Config c,const Graph::Visibility& visible,unsigned totalPaths=96000,
           unsigned totalRays=200000,unsigned totalRoots=32768){
   frames_.clear(); ready_=false;
   if(knots.size()<2||knots.size()>MaxKnots||totalPaths>Graph::MaxPaths||!totalRays||totalRoots>65536)return false;
   frames_.resize(knots.size());
   const size_t count=knots.front().size();
   for(size_t i=0;i<knots.size();i++){
     if(knots[i].size()!=count||!totalRays){frames_.clear();return false;}
     Config local=c;
     local.maxPaths=std::min(c.maxPaths,totalPaths);
     local.maxRays=std::min(c.maxRays,totalRays);
     if(!frames_[i].bake(nodes,knots[i],local,visible)){frames_.clear();return false;}
     const auto& stats=frames_[i].stats();
     if(stats.rootCount>totalRoots){frames_.clear();return false;}
     totalRays-=stats.rays;
     totalPaths-=stats.pathCount;
     totalRoots-=stats.rootCount;
   }
   ready_=true;return true;
 }
 const Graph* frame(double phase)const{
   return ready_?&frames_[nearestKnot(phase,unsigned(frames_.size()))]:nullptr;
 }
 size_t count()const{return ready_?frames_.size():0;}
private:
 bool ready_=false;
 std::vector<Graph> frames_;
};
}

#include "foliage.hpp"
#include "curved.hpp"
namespace C=rugid::tree::curved;
#include <chrono>
#include <sys/resource.h>
#include <numeric>
namespace T=rugid::tree;
using namespace leaves;
struct Grove{std::vector<T::State> canonical;State leaf;Grove(size_t n):leaf(n){canonical.reserve(32);}};
Grove build(size_t count,uint32_t age_years=45){
 Grove g(count);auto&s=g.leaf;
 for(uint32_t i=0;s.n()<count;i++){
  uint32_t id=i+1;auto kind=T::Species(i%6);auto t=T::make_tree(id,0x515151515555ull+17*i,kind,age_years*T::HOURS_PER_YEAR,200*24);
  int32_t ax=int32_t(i%4)*24-36,az=int32_t(i/4)*24-36;Vec anchor{float(ax),0,float(az)};s.trees.push_back({anchor,id,uint8_t(kind)});
  for(auto const& b:C::branches(t)){
   if(!b.active)continue;
   auto p=[&](T::Vec3 q){return anchor+Vec{q.x*1e-6f,q.y*1e-6f,q.z*1e-6f};};
   s.branch.push_back({p(b.start_um),p(b.end_um),b.radius_um0*1e-6f,i,b.branch_index,p(b.p1_um),p(b.p2_um),b.tip_um0*1e-6f,true,b.leaf_slots,255});
   if(b.leaf_slots)for(uint16_t g=0;g<C::TWIGLETS;g++){auto w=C::twiglet(t,b,g);s.branch.push_back({p(w.start_um),p(w.end_um),w.radius_um0*1e-6f,i,b.branch_index,p(w.p1_um),p(w.p2_um),w.tip_um0*1e-6f,true,0,uint8_t(g)});}
   for(uint16_t k=1;k<=b.leaf_slots&&s.n()<count;k++){
    auto a=C::leaf(t,b,k);if(!a.living)continue;
    s.add(a.id,i,{a.position_um.x*1e-6f,a.position_um.y*1e-6f,a.position_um.z*1e-6f},a.blade_mm, a.id);
    size_t j=s.n()-1;s.x[j]=a.position_um.x;s.y[j]=a.position_um.y;s.z[j]=a.position_um.z;s.yaw[j]=a.yaw;s.pitch[j]=a.pitch;s.phase[j]=a.phase;s.season[j]=uint8_t(T::mix(a.id)%60);s.flags[j]=a.living;
   }
  }
  g.canonical.push_back(std::move(t));
 }
 s.sorted_unique();assert(s.n()==count);return g;
}
uint64_t canonical_checksum(const Grove&g){uint64_t h=1469598103934665603ull;for(auto&t:g.canonical){auto b=T::snapshot(t);for(auto q:b){h^=q;h*=1099511628211ull;}}return h;}

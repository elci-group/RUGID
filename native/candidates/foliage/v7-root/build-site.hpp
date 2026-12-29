#include "anchors.hpp"
#include <limits>
struct Bound {float radial=0,top=-1e9f;};
static float rad(T::Vec3 v){return std::hypot(float(v.x),float(v.z))*1e-6f;}
static void branchBound(Bound& q,const C::CubicBranch& b){
 float r=std::max(b.radius_um0,b.tip_um0)*1e-6f*2.5f;
 for(auto p:{b.start_um,b.p1_um,b.p2_um,b.end_um}) q.radial=std::max(q.radial,rad(p)+r);
 for(unsigned j=0;j<=24;j++){auto p=C::point_um(b,j*65535/24);q.top=std::max(q.top,p.y*1e-6f+r);}
}
Grove buildSite(){
 Grove g(100000);auto&s=g.leaf;
 for(const auto& a:chosen){
  auto seed=T::mix(uint64_t(a.id)^0x4443452d563645ull);
  // Use the canonical growth control to fit observed proxy height, not an arbitrary post-mesh stretch.
  // Freeze exact prior canonical state/age, not refit to slightly changed precision.
  uint32_t hours=a.id==3705667585u?96030u:97998u;
  auto stateAt=[&](uint32_t h){return T::make_tree(a.id,seed,T::Species::SilverBirch,h,200*24);};
  auto t=stateAt(hours);auto ti=uint32_t(g.canonical.size());Vec anchor{a.x,a.y,a.z};s.trees.push_back({anchor,a.id,uint8_t(t.species)});Bound bnd;size_t old=s.n(),oldPaths=s.branch.size();
  auto bs=C::branches(t);
  auto p=[&](T::Vec3 q){return anchor+Vec{q.x*1e-6f,q.y*1e-6f,q.z*1e-6f};};
  for(auto const& b:bs){
   if(!b.active)continue;branchBound(bnd,b);
   s.branch.push_back({p(b.start_um),p(b.end_um),b.radius_um0*1e-6f,ti,b.branch_index,p(b.p1_um),p(b.p2_um),b.tip_um0*1e-6f,true,b.leaf_slots,255});
   if(b.leaf_slots)for(uint16_t j=0;j<C::TWIGLETS;j++){auto w=C::twiglet(t,b,j);branchBound(bnd,w);s.branch.push_back({p(w.start_um),p(w.end_um),w.radius_um0*1e-6f,ti,b.branch_index,p(w.p1_um),p(w.p2_um),w.tip_um0*1e-6f,true,0,uint8_t(j)});}
   for(uint16_t k=1;k<=b.leaf_slots;k++){
    auto l=C::leaf(t,b,k);if(!l.living)continue;
    const float blade=l.blade_mm*.001f;
    bnd.radial=std::max(bnd.radial,rad(l.position_um)+blade*1.5f);bnd.top=std::max(bnd.top,l.position_um.y*1e-6f+blade);
    s.add(l.id,ti,{l.position_um.x*1e-6f,l.position_um.y*1e-6f,l.position_um.z*1e-6f},l.blade_mm,l.id);
    size_t j=s.n()-1;s.x[j]=l.position_um.x;s.y[j]=l.position_um.y;s.z[j]=l.position_um.z;s.yaw[j]=l.yaw;s.pitch[j]=l.pitch;s.phase[j]=l.phase;s.season[j]=uint8_t(T::mix(l.id)%60);s.flags[j]=l.living;
   }
  }
  // Conservative displacement allowance: actual V6E wind plus flutter from immutable root-relative envelope.
  float Y=std::abs(a.y)+bnd.top+1.f;float wind=(.002f*Y+.0005f*Y*Y)*1.1f+.025f;
  float clearanceRadius=bnd.radial+wind+.1f;assert(s.n()>old && std::abs(bnd.top-a.height)<.18f);
  std::cout<<"anchor "<<a.id<<" root "<<a.x<<","<<a.y<<","<<a.z<<" target "<<a.height<<" canonical_bound_height "<<bnd.top<<" conservative_radius "<<clearanceRadius<<" growth_hours "<<hours<<" seed "<<seed<<" leaves "<<s.n()-old<<" paths "<<s.branch.size()-oldPaths<<" snapshot "<<T::hex(T::digest(T::snapshot(t)))<<"\n";
  g.canonical.push_back(std::move(t));
 }
 s.sorted_unique();assert(g.canonical.size()==2);return g;
}

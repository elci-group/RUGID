#include "vehicle-crumple-ffi.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace rugid_tough;
int main(){
 static_assert(sizeof(VehicleZoneDelta)==16,"overlay stores only four fields per changed zone");
 static_assert(sizeof(VehicleDamage)<=48,"pristine actors must not embed dense state");
 constexpr float maxima[]={.42f,.42f,.37f,.37f,.26f,.26f};
 std::array<VehicleDamage,128> fleet{};
 for(auto& actor:fleet)assert(!actor.zones&&!actor.mountDelta);
 assert(!fleet[0].impact({0,{0,0,1},100,1,100,.04f,1}).applied);
 assert(!fleet[0].zones&&!fleet[0].mountDelta);
 int applied=0,compares=0,mountChanges=0;uint32_t random=391737u;
 for(auto& actor:fleet){
   VehicleCrumpleState dense{};VehicleMountState denseMount{};std::array<float,6> denseDepth{};
   for(unsigned step=0;step<23;step++){
     random=1664525u*random+1013904223u;
     const float velocity=3.f+(random%1200u)*.01f;
     const float dx=(random&1)?-.44f:.44f;
     const unsigned axis=(random>>4)&3u;
     const std::array<float,3> normal = axis==0?std::array<float,3>{0,0,1}:axis==1?std::array<float,3>{0,0,-1}:axis==2?std::array<float,3>{-1,0,0}:std::array<float,3>{1,0,0};
     VehicleCrumpleHit original{dx,normal,104.f*velocity,velocity,100.f,.04f,1.f};
     auto p=original;p.share*=.88f;
     auto expected=rugid_crumple_v1(&dense,p);
     const auto pre=actor;
     actor.relatch=0;auto c=actor.impact(p);
     assert(!memcmp(&c,&expected,sizeof(c)));
     if(c.applied){
       ++applied;denseDepth[c.zone]=maxima[c.zone]*c.factor;
       const float zz=normal[2]*2.01f;
       const float budget=float(std::min(std::max(0.,double(original.impulse)*velocity-double(original.impulse)*original.impulse/200.),.5*100.*velocity*velocity*(1.-double(original.restitution)*original.restitution)))*.12f;
       const auto old=denseMount.revision;
       auto witness=rugid_vehicle_mounts_v1(&denseMount,{dx,zz,.94f,2.45f,denseDepth[c.zone],budget,c.zone});
       actor.support(c,original,zz,.94f,2.45f);
       if(witness.revision>old){++mountChanges;const auto q=actor.lastMount();assert(!memcmp(&witness,&q,sizeof(q)));}
       else assert(actor.mountDelta==pre.mountDelta);
       for(const auto& q:*actor.zones){assert(q.energy==dense.energy[q.zone]&&q.revision==dense.revision[q.zone]);}
       if(actor.mountDelta){
        for(unsigned slot=0;slot<denseMount.damage.size();slot++){
         float patch=0;
         for(const auto& x:actor.mountDelta->seams)if(x.seam==slot)patch=x.damage;
         assert(patch==denseMount.damage[slot]);
        }
       }
       assert(actor.zones!=pre.zones);
     }else assert(actor.zones==pre.zones);
     const auto weights=actor.depths();
     assert(!memcmp(weights.data(),denseDepth.data(),sizeof(denseDepth)));
     assert(actor.zoneDiffCount()==std::count_if(denseDepth.begin(),denseDepth.end(),[](float f){return f>0;}));
     if(pre.zones&&c.applied)assert(pre.depthFor(c.zone)<=actor.depthFor(c.zone));
     ++compares;
   }
 }
 fleet[0]=VehicleDamage{};assert(!fleet[0].zones&&!fleet[0].mountDelta); // recycling admits a pristine token
 assert(compares==2944&&applied>800&&mountChanges>100);
 printf("dense_sparse_abi_comparisons=%d zone_updates=%d mount_updates=%d pristine_payload_bytes=0 per_actor_inline=%zu delta_bytes=%zu exact=1 cache_reset=1\n",compares,applied,mountChanges,sizeof(VehicleDamage),sizeof(VehicleZoneDelta));
}

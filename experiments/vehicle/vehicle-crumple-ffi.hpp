#pragma once
#include <array>
#include <algorithm>
#include <cstdint>
#include <memory>
#include <vector>
namespace rugid_tough {
struct VehicleCrumpleState{std::array<float,6> energy{};std::array<uint32_t,6> revision{};};
struct VehicleCrumpleHit{float x;std::array<float,3> normal;float impulse,closing,reducedMass,restitution,share;};
struct VehicleCrumpleChange{uint32_t applied,zone,revision;float factor;};
static_assert(sizeof(VehicleCrumpleState)==48&&sizeof(VehicleCrumpleHit)==36&&sizeof(VehicleCrumpleChange)==16);
#ifdef TEEF_ZONAL_CRUMPLE
extern "C" VehicleCrumpleChange rugid_crumple_v1(VehicleCrumpleState*,VehicleCrumpleHit);
#endif
#ifdef TEEF_STRUCTURAL_MOUNTS
struct VehicleMountState{std::array<float,17> damage{};uint32_t broken=0,detached=0,revision=0,cracked=0;};
struct VehicleMountImpact{float x,z,halfWidth,halfLength,depth,work;uint32_t zone;};
struct VehicleMountChange{uint32_t broken,detached,revision,cracked;float usedJ,maximumNPerMM;};
static_assert(sizeof(VehicleMountState)==84&&sizeof(VehicleMountImpact)==28&&sizeof(VehicleMountChange)==24);
extern "C" VehicleMountChange rugid_vehicle_mounts_v1(VehicleMountState*,VehicleMountImpact);
#endif
// Per-actor sparse, immutable damage overlays. Copies share the previous
// snapshot, never the mutable vector; a pristine actor allocates nothing.
struct VehicleZoneDelta {uint32_t zone,revision;float energy,depth;};
#ifdef TEEF_STRUCTURAL_MOUNTS
struct VehicleSeamDelta {uint32_t seam;float damage;};
struct VehicleMountDelta {VehicleMountChange result{};std::vector<VehicleSeamDelta> seams;};
#endif
struct VehicleDamage{
 std::shared_ptr<const std::vector<VehicleZoneDelta>> zones{};
 uint32_t lastContact=0;
 float relatch=0;
#ifdef TEEF_STRUCTURAL_MOUNTS
 std::shared_ptr<const VehicleMountDelta> mountDelta{};
 VehicleMountChange lastMount() const{return mountDelta?mountDelta->result:VehicleMountChange{};}
 size_t seamDiffCount() const{return mountDelta?mountDelta->seams.size():0;}
 size_t seamDiffBytes() const{return seamDiffCount()*sizeof(VehicleSeamDelta);}
 void support(VehicleCrumpleChange c,VehicleCrumpleHit h,float z,float halfWidth,float halfLength){
  if(!c.applied||c.zone>=6)return;
  const double j=h.impulse,v=h.closing,m=h.reducedMass,e=h.restitution;
  if(!(j>0&&v>0&&m>0&&e>=0&&e<=1))return;
  const float budget=float(std::min(std::max(0.,j*v-j*j/(2.*m)),.5*m*v*v*(1.-e*e)))*h.share*.12f;
  VehicleMountState scratch{};
  const auto old=lastMount();
  scratch.broken=old.broken;scratch.detached=old.detached;scratch.revision=old.revision;scratch.cracked=old.cracked;
  if(mountDelta)for(const auto& seam:mountDelta->seams)scratch.damage[seam.seam]=seam.damage;
  const auto next=rugid_vehicle_mounts_v1(&scratch,{h.x,z,halfWidth,halfLength,depthFor(c.zone),budget,c.zone});
  if(next.revision<=old.revision)return;
  auto diff=std::make_shared<VehicleMountDelta>();diff->result=next;
  diff->seams.reserve(size_t(std::count_if(scratch.damage.begin(),scratch.damage.end(),[](float x){return x>0.f;})));
  for(uint32_t i=0;i<scratch.damage.size();i++)if(scratch.damage[i]>0.f)diff->seams.push_back({i,scratch.damage[i]});
  mountDelta=std::move(diff);
 }
#endif
 size_t zoneDiffCount() const{return zones?zones->size():0;}
 size_t zoneDiffBytes() const{return zoneDiffCount()*sizeof(VehicleZoneDelta);}
 float depthFor(unsigned id) const{
  if(zones)for(const auto& q:*zones)if(q.zone==id)return q.depth;
  return 0.f;
 }
 std::array<float,6> depths() const{
  std::array<float,6> out{};if(zones)for(const auto& q:*zones)out[q.zone]=q.depth;
  return out;
 }
 VehicleCrumpleChange impact(VehicleCrumpleHit hit,bool live=true){
  if(!live||(relatch>0&&hit.closing<4.2f))return {};
#ifdef TEEF_ZONAL_CRUMPLE
  VehicleCrumpleState scratch{};
  if(zones)for(const auto& q:*zones){scratch.energy[q.zone]=q.energy;scratch.revision[q.zone]=q.revision;}
  const auto c=rugid_crumple_v1(&scratch,hit);
  constexpr float maxima[]={.42f,.42f,.37f,.37f,.26f,.26f};
  if(c.applied&&c.zone<6){
   const VehicleZoneDelta change{c.zone,c.revision,scratch.energy[c.zone],maxima[c.zone]*c.factor};
   const bool existed=depthFor(c.zone)>0.f;
   auto result=std::make_shared<std::vector<VehicleZoneDelta>>();
   result->reserve(zoneDiffCount()+unsigned(!existed));
   if(zones)for(const auto& q:*zones)if(q.zone<c.zone)result->push_back(q);
   result->push_back(change);
   if(zones)for(const auto& q:*zones)if(q.zone>c.zone)result->push_back(q);
   zones=std::move(result);++lastContact;relatch=.16f;
  }
  return c;
#else
  (void)hit;return {};
#endif
 }
};
}

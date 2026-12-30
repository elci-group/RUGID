#pragma once
#include <cstdint>
#include <algorithm>
#include <array>
#include <cmath>
#include <optional>
#include <stdexcept>
namespace antix {
enum class Status { Unknown, Feasible, Blocked, Horizon };
struct Estimate {
 int candidate=0,ticks=0; Status status=Status::Unknown;
 uint64_t trace=0,version=0; double progress=0,effort=0,clearance=0;
};
struct Limits {int tickBudget=2400, horizon=1200; bool urgent=false;};
struct Decision {std::array<Estimate,2> rp{};std::optional<int> preference;int used=0;bool delegated=false;};
// The caller supplies a frozen observation and a value-copy of accepted motion
// state to its sandbox. Status describes a finite game-model projection only.
template<class Trial>
Decision estimate(uint64_t version,Limits limits,Trial trial,bool reverse=false) {
 if(version==0||limits.tickBudget<0||limits.tickBudget>2400||limits.horizon<1||limits.horizon>1200)throw std::invalid_argument("Antix budget");
 Decision d;
 for(int j=0;j<2;j++){d.rp[j].candidate=j;d.rp[j].version=version;}
 if(limits.urgent||limits.tickBudget<2){d.delegated=true;return d;}
 int slice=std::min(limits.horizon,limits.tickBudget/2);
 for(int i=0;i<2;i++){
  int j=reverse?1-i:i; d.rp[j]=trial(j,slice);auto&e=d.rp[j];if(e.candidate!=j||e.ticks<0||e.ticks>slice||e.status==Status::Unknown||e.effort<0||e.clearance<0||!std::isfinite(e.effort)||!std::isfinite(e.clearance)||!std::isfinite(e.progress))throw std::logic_error("Antix invalid estimate");
  e.version=version;d.used+=e.ticks;
  
 }
 for(int j=0;j<2;j++){const auto&e=d.rp[j];if(e.status==Status::Feasible&&(!d.preference||e.ticks<d.rp[*d.preference].ticks||(e.ticks==d.rp[*d.preference].ticks&&e.effort<d.rp[*d.preference].effort)))d.preference=j;}
 if(!d.preference)d.delegated=true;
 return d;
}
inline bool valid(const Estimate&e,uint64_t version){return e.version==version&&e.status==Status::Feasible;}
}

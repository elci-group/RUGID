#pragma once
// RUGID Trauma: voluntary exercise/reconditioning only.
// All state and ledger amounts are dimensionless gameplay indices, not human force,
// damage, injury tolerance, anatomical loading or clinical measurements.
#include "submacro_pool.hpp"
#include <array>
#include <cstdint>
#include <algorithm>
#include <limits>
#include <stdexcept>
#include <vector>
namespace trauma_exertion {
using I=std::int64_t; using U=std::uint32_t;
constexpr I Q=1000000;
enum class Motion:U {Hold,Shorten,Lengthen};
inline I bounded(I x){return std::clamp<I>(x,0,Q);}
inline I mul(I a,I b){return a*b/Q;}
inline I towards(I a,I b,I tau){const I d=b-a;if(!d)return a;const I k=std::max<I>(1,std::abs(d)/std::max<I>(1,tau));return a+(d>0?k:-k);}
inline void norm(I x){if(x<0||x>Q)throw std::invalid_argument("normalized exercise value");}
struct Context {I conditioning=Q/2,supply=Q,hydration=Q,nutrition=Q,wake=Q,heat=0;bool sleeping=false;
 void validate()const{for(I x:{conditioning,supply,hydration,nutrition,wake,heat})norm(x);}
};
// An author specifies voluntary activity only. There are no injury, impact, nerve
// suppression, body location, force, weapon or damage inputs.
struct Command {I effort=0;Motion motion=Motion::Hold;
 void validate()const{norm(effort);if(U(motion)>U(Motion::Lengthen))throw std::invalid_argument("motion");}
};
struct PoolState {
 I activation=0,phosphagen=Q,glycogen=Q,oxidative=0,exchange=0,localFatigue=0;
 bool operator==(const PoolState& x)const{return activation==x.activation&&phosphagen==x.phosphagen&&glycogen==x.glycogen&&oxidative==x.oxidative&&exchange==x.exchange&&localFatigue==x.localFatigue;}
};
struct State {
 std::array<PoolState,3> pool{};
 I centralFatigue=0,remodelling=0,recoverySignal=0;
 std::uint64_t tick=0;
 bool operator==(const State& s)const{return pool==s.pool&&centralFatigue==s.centralFatigue&&remodelling==s.remodelling&&recoverySignal==s.recoverySignal&&tick==s.tick;}
};
struct Flux {
 I demand=0,oxidative=0,phosphagen=0,glycolytic=0,unserved=0;
 I pcrSpent=0,pcrRestored=0,glySpent=0,glyRestored=0;
 I exchangeProduced=0,exchangeUsed=0;
 bool valid()const{return demand==oxidative+phosphagen+glycolytic+unserved
  &&pcrSpent==phosphagen&&demand>=0&&oxidative>=0&&phosphagen>=0&&glycolytic>=0&&unserved>=0;}
};
struct Result {
 State state;std::array<Flux,3> flux{};
 I readiness=Q,peripheral=0,meanRecruitment=0;
 bool asleep=false;
};
// Exercise presets: synthetic type-I-like, intermediate and type-II-like populations.
// Neither anatomical identities nor calibrated muscle fibre distributions.
struct Preset {I start,driveTau,relaxTau,demandCap,oxidativeCap,glyCap,recoverTau,weight;};
inline constexpr std::array<Preset,3> presets{{
 {0,3,4,18000,15500,6000,220,420000},
 {220000,2,3,23500,14500,10000,300,360000},
 {550000,1,3,29000,11500,14500,410,220000}
}};
inline I effectiveRest(Context c){
 // Normal resource modulation, never models oxygen deprivation or restricted circulation.
 return mul(mul((Q+c.supply)/2,(Q+c.hydration)/2), (Q+c.wake)/2);
}
inline I readout(const State&s){
 I sum=0;for(std::size_t i=0;i<3;++i){
  const auto &p=s.pool[i];
  // Read-only indicator of voluntary exercise restoration, not a combat or impairment gate.
  I score=Q-mul(360000,p.localFatigue)-mul(130000,Q-p.phosphagen)-mul(180000,Q-p.glycogen);
  sum+=mul(presets[i].weight,score);
 }
 return bounded(sum-mul(240000,s.centralFatigue));
}
inline bool validState(const State&s){
 if(s.centralFatigue<0||s.centralFatigue>Q||s.remodelling<0||s.remodelling>Q||s.recoverySignal<0||s.recoverySignal>Q)return false;
 for(auto&p:s.pool)for(auto x:{p.activation,p.phosphagen,p.glycogen,p.oxidative,p.exchange,p.localFatigue})if(x<0||x>Q)return false;
 return true;
}
inline Result advance(const State&old,Command cmd,Context ctx){
 if(!validState(old)||old.tick==std::numeric_limits<std::uint64_t>::max())throw std::invalid_argument("state");
 cmd.validate();ctx.validate();Result out;out.state=old;out.state.tick++;out.asleep=ctx.sleeping;
 I e=ctx.sleeping?0:cmd.effort;
 I rest=effectiveRest(ctx),food=mul(rest,ctx.nutrition);
 I motion=cmd.motion==Motion::Shorten?Q:cmd.motion==Motion::Hold?850000:650000;
 I recruit=0,weightedFatigue=0;
 for(std::size_t i=0;i<3;++i) {
  auto &p=out.state.pool[i];auto& f=out.flux[i];const auto &cfg=presets[i];const auto &before=old.pool[i];
  I target=e<=cfg.start?0:(e-cfg.start)*Q/(Q-cfg.start);
  p.activation=towards(p.activation,target,target>=p.activation?cfg.driveTau:cfg.relaxTau);
  if(ctx.sleeping)p.activation=0;
  p.oxidative=towards(p.oxidative,p.activation,p.activation>=p.oxidative?60:100);
  // Demand/three supply streams are integer effort-equivalent credit units. This is
  // an accounting model of exercise, not molar ATP, glycolysis stoichiometry or energy in joules.
  f.demand=mul(mul(p.activation,motion),cfg.demandCap);
  I aerobicRoom=mul(mul(p.oxidative,(700000+mul(300000,ctx.conditioning))),cfg.oxidativeCap);
  f.oxidative=std::min(f.demand,aerobicRoom);
  I remaining=f.demand-f.oxidative;
  I fastRequest=mul(remaining,i==0?420000:i==1?610000:760000);
  f.phosphagen=std::min(p.phosphagen,fastRequest);
  f.pcrSpent=f.phosphagen;p.phosphagen-=f.pcrSpent;remaining-=f.phosphagen;
  // Glycolytic supply is bounded by a virtual glycogen reserve. An authored
  // conversion scale maps stored substrate credits to model demand credits.
  constexpr I glycConv=38;
  I carbOx=std::min(p.glycogen,f.oxidative/150);
  I glycAvailable=p.glycogen-carbOx;
  f.glycolytic=std::min({remaining,cfg.glyCap,glycAvailable*glycConv});
  I glyCost=(f.glycolytic+glycConv-1)/glycConv;
  f.glySpent=carbOx+glyCost;p.glycogen-=f.glySpent;
  remaining-=f.glycolytic;f.unserved=remaining;
  // Explicit simultaneous recovery under little voluntary demand, using aerobic
  // availability as positive support only (no suppression, occlusion or damage model).
  I freeTime=Q-p.activation;
  I recTau=cfg.recoverTau*(1200000-mul(400000,ctx.conditioning))/Q;
  I pcrRoom=Q-p.phosphagen;
  I restoreRate=std::max<I>(pcrRoom?1:0,pcrRoom/std::max<I>(1,recTau));
  f.pcrRestored=std::min(pcrRoom,mul(mul(restoreRate,freeTime),rest));
  if(p.activation<50000&&pcrRoom&&f.pcrRestored==0&&rest>0)f.pcrRestored=1;
  p.phosphagen+=f.pcrRestored;
  I glyRoom=Q-p.glycogen;
  I glyRate=std::max<I>(glyRoom?1:0,glyRoom/50000);
  f.glyRestored=std::min(glyRoom,mul(mul(glyRate,freeTime),food));
  if(p.activation<50000&&glyRoom&&food>Q/2&&f.glyRestored==0)f.glyRestored=1;
  p.glycogen+=f.glyRestored;
  // Exchange proxy: glycolytic activity produces transferable substrate; oxidative
  // activity/rest also removes it. Never a "lactate poison" multiplier.
  f.exchangeProduced=std::min(Q-p.exchange,f.glycolytic/25);
  p.exchange+=f.exchangeProduced;
  f.exchangeUsed=std::min(p.exchange,p.exchange/400+f.oxidative/80);
  p.exchange-=f.exchangeUsed;
  I fatigueTarget=bounded(mul(p.activation,450000)+mul(Q-p.phosphagen,300000)
                    +mul(Q-p.glycogen,180000)+(f.unserved?90000:0));
  I fatigueTau=fatigueTarget>=p.localFatigue?(60-int(i)*14):(200+int(i)*50);
  p.localFatigue=towards(p.localFatigue,fatigueTarget,fatigueTau);
  recruit+=mul(cfg.weight,p.activation);weightedFatigue+=mul(cfg.weight,p.localFatigue);
  if(!f.valid()||p.phosphagen!=before.phosphagen-f.pcrSpent+f.pcrRestored
      ||p.glycogen!=before.glycogen-f.glySpent+f.glyRestored
      ||p.exchange!=before.exchange+f.exchangeProduced-f.exchangeUsed)throw std::logic_error("exercise ledger mismatch");
 }
 // Sustained voluntary work generates a slowly varying central effort signal.
 I centralTarget=mul(e,550000+mul(250000,ctx.heat));
 out.state.centralFatigue=towards(old.centralFatigue,centralTarget,centralTarget>=old.centralFatigue?6500:1800);
 // Slow training/remodelling demand is a qualitative, reversible activity signal,
 // not an injury score, return-to-play decision or a clinical tissue-healing clock.
 I remTarget=mul(e,cmd.motion==Motion::Lengthen?650000:350000);
 out.state.remodelling=towards(old.remodelling,remTarget,remTarget>=old.remodelling?24000:180000);
 I resourceTarget=mul(mul(ctx.nutrition,ctx.hydration),ctx.sleeping?Q:(Q-e));
 out.state.recoverySignal=towards(old.recoverySignal,resourceTarget,6000);
 out.meanRecruitment=bounded(recruit);out.peripheral=bounded(weightedFatigue);out.readiness=readout(out.state);
 if(!validState(out.state))throw std::logic_error("state bound");
 return out;
}
struct BenchResult {I activeSeries,passiveRestraint,total;};
// Fictional normalized educational schematic: muscle → series tendon path;
// passive joint restraint is a separate parallel role. No real force/angles/tear model.
inline BenchResult bench(I active,I travel,I passiveWeight){
 norm(active);norm(travel);norm(passiveWeight);
 I series=mul(active,Q-mul(150000,travel));I slack=travel<=250000?0:(travel-250000)*Q/750000;
 I passive=mul(passiveWeight,mul(slack,slack));return {series,passive,series+passive};
}
// Whole cohort transaction and actual Submacro persistent executor. Worker outputs
// index-addressed results only. On invalid input/throw zero state publishes.
inline std::vector<Result> tick(std::vector<State>&states,const std::vector<Command>&cmd,const std::vector<Context>&ctx,rugid_submacro::Pool&pool){
 if(states.size()!=cmd.size()||states.size()!=ctx.size()||states.size()>65536)throw std::invalid_argument("cohort dimensions");
 std::vector<Result> next(states.size());pool.run(states.size(),[&](std::size_t a,std::size_t b,unsigned){for(std::size_t k=a;k<b;++k)next[k]=advance(states[k],cmd[k],ctx[k]);});
 for(std::size_t k=0;k<states.size();++k)states[k]=next[k].state;
 return next;
}
// Fixed-format little endian checkpoint, FNV detects accidental corruption only.
inline std::uint64_t hash(const std::vector<std::uint8_t>&b,std::size_t count){std::uint64_t h=14695981039346656037ULL;for(std::size_t i=0;i<count;++i){h^=b[i];h*=1099511628211ULL;}return h;}
inline void put(std::vector<std::uint8_t>&b,std::uint64_t v){for(int i=0;i<8;++i)b.push_back(std::uint8_t(v>>(8*i)));}
inline std::vector<std::uint8_t> checkpoint(const State&s){
 if(!validState(s))throw std::invalid_argument("snapshot state");std::vector<std::uint8_t>b;put(b,0x4558455200000005ULL);put(b,s.tick);
 for(const auto&p:s.pool)for(auto v:{p.activation,p.phosphagen,p.glycogen,p.oxidative,p.exchange,p.localFatigue})put(b,std::uint64_t(v));
 for(auto v:{s.centralFatigue,s.remodelling,s.recoverySignal})put(b,std::uint64_t(v));put(b,hash(b,b.size()));return b;
}
inline State restore(const std::vector<std::uint8_t>&b){
 if(b.size()!=192)throw std::invalid_argument("snapshot size");std::size_t p=0;
 auto get=[&](){std::uint64_t v=0;for(int j=0;j<8;++j)v|=std::uint64_t(b[p++])<<(j*8);return v;};
 auto val=[&](){const auto v=get();if(v>Q)throw std::invalid_argument("snapshot range");return I(v);};
 if(get()!=0x4558455200000005ULL)throw std::invalid_argument("snapshot ABI");State s;s.tick=get();
 for(auto&x:s.pool){x.activation=val();x.phosphagen=val();x.glycogen=val();x.oxidative=val();x.exchange=val();x.localFatigue=val();}
 s.centralFatigue=val();s.remodelling=val();s.recoverySignal=val();if(get()!=hash(b,b.size()-8)||!validState(s))throw std::invalid_argument("snapshot checksum");return s;
}
}

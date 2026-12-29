#pragma once
#include "rugid/trauma_exertion.hpp"
// Exact Trauma Cellular 0.4 adapter: consumes only normal exercise context and
// whole-body resources, does not modify legacy HumanActor, regions or damage code.
#include "biology.hpp"
namespace trauma_exertion {
inline Context exerciseContext(const trauma_body::Profile&profile,
                                const bio::Context&legacy,const bio::Reserves&resources){
 if(profile.conditioning>trauma_body::One||!legacy.valid())throw std::invalid_argument("legacy input");
 auto fixed=[](double x){if(!std::isfinite(x)||x<0||x>1)throw std::invalid_argument("legacy resource");return I(x*Q+.5);};
 Context c;c.conditioning=I(profile.conditioning)*Q/trauma_body::One;
 c.supply=I(legacy.supply)*Q/trauma_body::One;c.heat=I(legacy.heat)*Q/trauma_body::One;
 c.nutrition=fixed(resources.fuel);c.hydration=fixed(resources.water);c.wake=fixed(resources.wake);c.sleeping=legacy.sleeping;c.validate();return c;
}
// Separate clock for voluntary exercise. 24 legacy ticks (240 Hz) -> 0.1 s.
// Caller supplies exercise intent only, not legacy combat commands or local region axes.
class ExerciseSidecar {
 State state_{}; std::array<I,7> sums_{};unsigned n_=0,sleep_=0;Motion motion_=Motion::Hold;
 public:
 const State&state()const{return state_;}unsigned partialTicks()const{return n_;}
 bool advance240(Command exercise,Context c,Result&result){
  exercise.validate();c.validate();
  if(n_&&exercise.motion!=motion_)throw std::invalid_argument("exercise motion changes only at batch boundary");
  auto sums=sums_;auto sleep=sleep_+unsigned(c.sleeping);auto n=n_+1;
  std::array<I,7> x{{c.sleeping?0:exercise.effort,c.conditioning,c.supply,c.hydration,c.nutrition,c.wake,c.heat}};
  for(std::size_t i=0;i<x.size();++i)sums[i]+=x[i];
  if(n<24){sums_=sums;sleep_=sleep;n_=n;motion_=exercise.motion;return false;}
  Context mean{sums[1]/24,sums[2]/24,sums[3]/24,sums[4]/24,sums[5]/24,sums[6]/24,sleep==24};
  auto next=advance(state_,{sums[0]/24,exercise.motion},mean);
  result=next;state_=next.state;sums_={};n_=0;sleep_=0;return true;
 }
 // Export only at a committed barrier: no dropped partial history.
 std::vector<std::uint8_t> save()const{if(n_!=0)throw std::logic_error("partial exercise tick");return checkpoint(state_);}
 void load(const std::vector<std::uint8_t>&b){if(n_!=0)throw std::logic_error("partial exercise tick");state_=restore(b);}
};
}

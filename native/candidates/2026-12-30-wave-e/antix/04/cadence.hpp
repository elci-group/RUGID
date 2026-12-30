#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <stdexcept>
namespace antix {
enum class Review { None, Local, Strategic };
struct Observation {
 uint64_t revision=1;
 double demand=0, uncertainty=0, discrepancy=0, urgency=0;
 bool lateStep=false;
};
struct ReviewPlan { Review kind=Review::None; int period=60, horizon=90; uint64_t revision=0; bool changed=false,phaseAdvanced=false; };
struct Timing { int fast=15,slow=60,cue=12,horizon=90; };
class Cadence {
 Timing timing;
 int lastTick=-1, lastReview=-60, pendingSince=-1;
 uint64_t accepted=0,seen=0;
 double filtered=0;
 static double unit(double x){if(!(std::isfinite(x)&&x>=0&&x<=1))throw std::invalid_argument("Antix cognitive observation");return x;}
public:
 explicit Cadence(Timing t={}):timing(t){if(t.fast<9||t.slow<t.fast||t.slow>120||t.cue<6||t.cue>30||t.horizon<30||t.horizon>180||t.slow>t.horizon)throw std::invalid_argument("Antix timing bounds");}
 ReviewPlan update(int tick,Observation o){
  if(tick!=lastTick+1 || !o.revision || o.revision<seen)throw std::invalid_argument("Antix time/revision");
  double load=std::max({unit(o.demand),unit(o.uncertainty),unit(o.discrepancy),unit(o.urgency)});
  // Fast attention recruitment and slower relaxation; no oscillation on a single noisy sample.
  filtered += (load-filtered)*(load>filtered?.23:.045);
  lastTick=tick;
  if(o.revision!=seen){if(accepted!=0&&pendingSince<0)pendingSince=tick;seen=o.revision;}
  const int period=std::clamp(int(std::lround(timing.slow-(timing.slow-timing.fast)*filtered)),timing.fast,timing.slow);
  ReviewPlan p{Review::None,period,timing.horizon,accepted,false};
  // No claim that a saccade is a conscious decision. The 200ms cue-processing
  // delay and 250-1000ms local cadence are tunable, research-informed game defaults.
  if(!accepted || (pendingSince>=0&&tick-pendingSince>=timing.cue&&tick-lastReview>=timing.fast)){
   accepted=seen;lastReview=tick;pendingSince=-1;return {Review::Strategic,period,timing.horizon,accepted,true};
  }
  // While a new version is being processed, retain prior decision, but don't publish a fresh estimate of old information.
  if(pendingSince>=0)return p;
  const int elapsed=tick-lastReview;
  const bool stepWindow=o.lateStep&&filtered>=.35&&elapsed>=std::max(timing.fast,(3*period+3)/4);
  if(elapsed>=period||stepWindow){lastReview=tick;p.kind=Review::Local;p.phaseAdvanced=stepWindow&&elapsed<period;}
  return p;
 }
};
}

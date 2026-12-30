#pragma once
// RUGID Reaction cadence scheduler: fictional game perception, not real hazard guidance.
// No discovered-source table scan of the world; only the externally delivered cues
// and successful callback observations may create/update observed fields.
#include "reaction.hpp"
#include <optional>
#include <limits>
namespace reaction::awareness {
constexpr int TicksPerMinute=3600,MinBand=10,MaxBand=120,FreshTTL=180,RetryLost=90;
struct Policy{
 int minCheckTicks=MinBand,maxCheckTicks=MaxBand,freshTicks=FreshTTL,retryTicks=RetryLost;
 double nearScale=3.,severityWeight=.62,proximityWeight=.27,magnitudeWeight=.08,noveltyWeight=.03;
};
struct Agent {double x=0,z=0;};
struct Cue {int source=-1;}; // externally emitted and admitted visible/audible discovery event
struct Track {
 bool discovered=false,known=false,occluded=false,hazard=false;
 int cueTick=-1,firstCue=-1,lastAttempt=-1,lastObserved=-1,nextDue=-1,lastChange=-1;
 double x=0,z=0,magnitude=0,severity=0,habituation=0,novelty=0;bool context=false;
 int success=0,attempts=0,misses=0,cueCount=0,expiryCount=0,worstAttemptGap=0,worstCueLatency=0;
};
struct Poll {int source=-1;int deadline=0;bool success=false,event=false,overdue=false;int age=-1,nextDue=0;double urgency=0,distance=0,confidence=0;};
struct Result {std::vector<Packet> packets;std::vector<Poll> polls;std::vector<int> expired;};
class Scheduler {
 std::array<Track,Sources> rows_{};int tick_=-1,budget_;Agent agent_{};Policy policy_{};
 static double clamp1(double x){return std::clamp(x,0.,1.);}
 static double distance(const Track &r,Agent a){return std::hypot(r.x-a.x,r.z-a.z);}
 double confidence(const Track&r,int t)const{if(!r.known||r.lastObserved<0)return 0.;return clamp1(1.-double(t-r.lastObserved)/policy_.freshTicks);}
 double urgency(const Track&r,int t,Agent a)const {
  if(!r.discovered)return 0.;
  if(!r.known)return .12; // uncertainty prompts bounded rechecks; no inferred severity
  const double near=1./(1.+std::pow(distance(r,a)/policy_.nearScale,2.));
  const double m=r.magnitude*(1.-.45*r.habituation);
  const double fresh=confidence(r,t),novel=r.novelty*std::exp(-std::max(0,t-r.lastChange)/50.);
  // Preserve the importance of a sustained significant source; habituation
  // only reduces its familiar sensory novelty contribution, not severity.
  return clamp1((policy_.severityWeight*r.severity+policy_.proximityWeight*near+policy_.magnitudeWeight*m+policy_.noveltyWeight*novel)*(.84+.16*fresh));
 }
 int interval(const Track&r,int t,Agent a)const{
  if(!r.known||r.occluded)return policy_.retryTicks;
  return std::clamp(int(std::lround(policy_.maxCheckTicks-(policy_.maxCheckTicks-policy_.minCheckTicks)*urgency(r,t,a))),policy_.minCheckTicks,policy_.maxCheckTicks);
 }
 static std::vector<Packet> canonical(int id,std::vector<Packet> p){
  std::sort(p.begin(),p.end(),[](const Packet&a,const Packet&b){return a.channel<b.channel;});
  if(p.size()>Channels)throw std::invalid_argument("awareness packet count");
  for(size_t j=0;j<p.size();j++){auto &q=p[j];
   if(q.source!=id||q.channel<0||q.channel>=Channels||!std::isfinite(q.value)||!std::isfinite(q.x)||!std::isfinite(q.z)||!std::isfinite(q.declaredRisk)||q.value<0||q.value>1||q.declaredRisk<0||q.declaredRisk>1)throw std::invalid_argument("awareness sample");
   if(j&&(p[j-1].channel==q.channel||p[0].x!=q.x||p[0].z!=q.z||p[0].hazard!=q.hazard||p[0].context!=q.context||p[0].declaredRisk!=q.declaredRisk))throw std::invalid_argument("awareness metadata");
  }return p;
 }
public:
 explicit Scheduler(int budget=2,Policy policy={}):budget_(budget),policy_(policy){
  if(budget<1||budget>Sources)throw std::invalid_argument("awareness budget");
  if(policy.minCheckTicks<1||policy.maxCheckTicks<policy.minCheckTicks||policy.maxCheckTicks>36000||policy.retryTicks<1||policy.retryTicks>policy.maxCheckTicks||policy.freshTicks<=maxAttemptGap()||policy.freshTicks>72000||!std::isfinite(policy.nearScale)||policy.nearScale<=0)throw std::invalid_argument("awareness interval");
  double total=0.;for(double w:{policy.severityWeight,policy.proximityWeight,policy.magnitudeWeight,policy.noveltyWeight}){if(!std::isfinite(w)||w<0)throw std::invalid_argument("awareness weight");total+=w;}if(total<=0||total>1.0000001)throw std::invalid_argument("awareness weight sum");
 }
 const Policy& policy()const{return policy_;}
 int capacity()const{return budget_;}
 const Track& track(int source)const{return rows_.at(source);}
 double priority(int source)const{return urgency(track(source),tick_,agent_);}
 double proximity(int source)const{return track(source).known?distance(track(source),agent_):-1.;}
 double freshness(int source)const{return confidence(track(source),tick_);}
 int cadence(int source)const{return interval(track(source),tick_,agent_);}
 // Max deferral: at most ceil(Sources/budget)-1 ticks once a source hard
 // deadline is reached. Hard deadline priority precedes cues and soft urgency.
 int maxAttemptGap()const{return policy_.maxCheckTicks+(Sources+budget_-1)/budget_-1;}
 template<class Query>
 Result advance(int tick,Agent agent,std::vector<Cue> cues,Query&& query){
  if(tick!=tick_+1||!std::isfinite(agent.x)||!std::isfinite(agent.z))throw std::invalid_argument("awareness tick");
  for(auto c:cues)if(c.source<0||c.source>=Sources)throw std::invalid_argument("awareness cue");
  std::sort(cues.begin(),cues.end(),[](auto a,auto b){return a.source<b.source;});
  cues.erase(std::unique(cues.begin(),cues.end(),[](auto a,auto b){return a.source==b.source;}),cues.end());
  tick_=tick;agent_=agent;Result out{};
  for(auto& r:rows_)if(r.known&&tick-r.lastObserved>=policy_.freshTicks){r.known=false;r.hazard=false;r.expiryCount++;out.expired.push_back(int(&r-rows_.data()));}
  for(auto c:cues){auto&r=rows_[c.source];if(!r.discovered){r.discovered=true;r.firstCue=tick;r.nextDue=tick;}if(r.cueTick<0)r.cueTick=tick;r.cueCount++;}
  struct Candidate{int id,hard,cue,late;double priority;};std::vector<Candidate>ready;
  for(int id=0;id<Sources;id++){auto&r=rows_[id];if(!r.discovered)continue;
   // An observer's motion changes distance to the LAST OBSERVED location
   // without access to the world. This can accelerate a due time immediately.
   const int hard=(r.lastAttempt>=0?r.lastAttempt:r.firstCue)+policy_.maxCheckTicks;
   int due=r.lastAttempt<0?tick:std::min(r.nextDue,r.lastAttempt+interval(r,tick,agent_));
   if(r.cueTick>=0||tick>=due||tick>=hard)ready.push_back({id,hard,r.cueTick,std::max(0,tick-due),urgency(r,tick,agent_)});
  }
  std::sort(ready.begin(),ready.end(),[&](const Candidate&a,const Candidate&b){
   bool ah=tick>=a.hard,bh=tick>=b.hard;if(ah!=bh)return ah;
   if(ah&&a.hard!=b.hard)return a.hard<b.hard;
   bool ac=a.cue>=0,bc=b.cue>=0;if(ac!=bc)return ac;
   if(ac&&a.cue!=b.cue)return a.cue<b.cue; // old pending cue beats new flood
   // deterministic lexicographic order; aging prevents soft-priority inversion
   double as=a.priority+.014*a.late,bs=b.priority+.014*b.late;
   if(as!=bs)return as>bs;return a.id<b.id;
  });
  if(int(ready.size())>budget_)ready.resize(budget_);
  for(auto c:ready){
   auto&r=rows_[c.id];Poll p{};p.source=c.id;p.event=c.cue>=0;p.overdue=tick>=c.hard;p.deadline=c.hard;p.age=r.lastObserved<0?-1:tick-r.lastObserved;p.urgency=c.priority;p.distance=r.known?distance(r,agent_):-1.;p.confidence=confidence(r,tick);
   if(r.lastAttempt>=0)r.worstAttemptGap=std::max(r.worstAttemptGap,tick-r.lastAttempt);r.lastAttempt=tick;r.attempts++;
   if(r.cueTick>=0){r.worstCueLatency=std::max(r.worstCueLatency,tick-r.cueTick);r.cueTick=-1;}
   // No query is made for undiscovered or nonselected sources. The callback
   // is the only source of updated magnitudes, positions, and visibility.
   auto samples=canonical(c.id,query(c.id));p.success=!samples.empty();
   if(p.success){double m=0.;for(auto&q:samples)m=std::max(m,q.value);auto q=samples.front();double sev=q.hazard?q.declaredRisk:0.;
    const double gap=(r.lastObserved>=0?tick-r.lastObserved:0);
    double change=r.lastObserved<0?1.:std::max({std::abs(m-r.magnitude),std::abs(sev-r.severity),std::min(1.,std::hypot(q.x-r.x,q.z-r.z)/2.),(q.hazard!=r.hazard)?1.:0.});
    if(change>.08||p.event){r.habituation=std::max(0.,r.habituation-.5*std::max(change,.2));r.novelty=std::max(change,p.event?.30:0.);r.lastChange=tick;}
    else r.habituation=clamp1(r.habituation+(gap/3600.)*(q.context?.90:.35));
    r.x=q.x;r.z=q.z;r.magnitude=m;r.severity=sev;r.hazard=q.hazard;r.context=q.context;r.known=true;r.occluded=false;r.lastObserved=tick;r.success++;
    out.packets.insert(out.packets.end(),samples.begin(),samples.end());
   }else{r.occluded=true;r.misses++;}
   r.nextDue=tick+interval(r,tick,agent_);p.nextDue=r.nextDue;out.polls.push_back(p);
  }
  return out;
 }
};
}

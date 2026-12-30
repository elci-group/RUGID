#pragma once
// Fictional gameplay stimulus controller. Numerical game intensities, not
// acoustic pressure, physiological measurements, or a fire/rescue model.
#include <array>
#include <vector>
#include <algorithm>
#include <cmath>
#include <stdexcept>
namespace reaction {
constexpr int Sources=8,Channels=3;enum Modality{Sound,Flash,Motion};
struct Packet {int source=0,channel=0;double value=0,x=0,z=0;bool hazard=false,context=false;double declaredRisk=0;};
struct Lane {double baseline=0,last=0,exposure=0,salience=0,novelty=0;bool known=false;int lastTick=-1;};
struct Observation {bool known=false,hazard=false,context=false;double x=0,z=0,risk=0,salience=0;int seenTick=-1;};
struct Output {double shock=0,attention=0;int focus=-1,emergency=-1;bool startle=false;};
class Reaction {
 std::array<std::array<Lane,Channels>,Sources> lanes{};std::array<Observation,Sources> obs{};double shock_=0;int refractory_=0,tick_=-1;
 static double unit(double v){return std::clamp(v,0.,1.);}
public:
 int starts=0,refractorySuppressions=0;
 Output step(int tick,std::vector<Packet> packets,double dt=1./60.,bool retain=false,int retainedTTL=180){
  if(tick!=tick_+1||!std::isfinite(dt)||fabs(dt-1./60.)>1e-12||(retain&&retainedTTL<=0))throw std::invalid_argument("reaction time");
  // Validate all packets, canonicalize order, reject duplicate channels
  // before mutating state. No packet ordering dependence.
  for(auto p:packets)if(p.source<0||p.source>=Sources||p.channel<0||p.channel>=Channels||!std::isfinite(p.value+p.x+p.z+p.declaredRisk)||p.value<0||p.value>1||p.declaredRisk<0||p.declaredRisk>1)throw std::invalid_argument("reaction packet");
  std::sort(packets.begin(),packets.end(),[](auto a,auto b){return a.source<b.source||(a.source==b.source&&a.channel<b.channel);});
  for(size_t i=1;i<packets.size();i++)if(packets[i].source==packets[i-1].source){
   auto a=packets[i-1],b=packets[i];if(a.channel==b.channel)throw std::invalid_argument("duplicate reaction channel");
   if(a.x!=b.x||a.z!=b.z||a.hazard!=b.hazard||a.context!=b.context||a.declaredRisk!=b.declaredRisk)throw std::invalid_argument("conflicting source metadata");
  }
  tick_=tick;shock_*=std::exp(-dt/.32);if(refractory_>0)refractory_--;std::array<bool,Sources> sampled{};for(auto p:packets)sampled[p.source]=true;
  for(int i=0;i<Sources;i++){auto&o=obs[i];o.salience=0;
   bool expired=o.seenTick<0||tick-o.seenTick>(retain?retainedTTL-1:120);
   if(!retain||sampled[i]||expired){o.risk=0;o.hazard=false;}
   if(expired)o.known=false;
  }
  for(auto&row:lanes)for(auto&l:row){l.salience*=std::exp(-dt/.20);l.exposure*=std::exp(-dt/8.0);if(l.lastTick<0||tick-l.lastTick>(retain?retainedTTL-1:120))l.known=false;}
  Output o;bool shockCandidate=false;
  for(auto p:packets){
   auto&l=lanes[p.source][p.channel];auto&s=obs[p.source];
   double novelty=std::max(0.,p.value-l.baseline),rise=std::max(0.,p.value-(l.known?l.last:l.baseline));
   // Context is explicit observed metadata. Habituation follows sustained
   // exposure; baseline convergence is quicker once context is known.
   l.exposure=unit(l.exposure+dt*p.value*.85);
   double weight=p.channel==Sound?1.0:p.channel==Flash?.93:1.08;
   double raw=weight*(.53*novelty+.32*rise+.15*p.value)*(1-.68*l.exposure);
   l.salience=std::max(l.salience,raw);l.novelty=novelty;l.known=true;l.lastTick=tick;
   if(p.channel==Sound&&p.value>=.83&&novelty>=.31&&rise>=.46)shockCandidate=true;
   l.baseline+=std::clamp(dt*(p.context?2.8:.42),0.,1.)*(p.value-l.baseline);l.last=p.value;
   s.known=true;s.seenTick=tick;s.x=p.x;s.z=p.z;s.context=p.context;
   if(p.hazard){s.hazard=true;s.risk=std::max(s.risk,p.declaredRisk);}
  }
  if(shockCandidate){if(!refractory_){shock_=std::max(shock_,.92);refractory_=90;starts++;o.startle=true;}else refractorySuppressions++;}
  // Absent packet is not an observed zero; retain bounded perceptual
  // attention decay from known lanes, but emergency priority uses only
  // fresh hazard evidence in this tick.
  for(int i=0;i<Sources;i++){double sum=0;for(auto&l:lanes[i])if(l.known)sum+=l.salience;obs[i].salience=unit(sum);}
  o.shock=shock_;double bestFocus=.045,bestRisk=.35;
  for(int i=0;i<Sources;i++){auto&s=obs[i];if(!s.known)continue;
   double f=s.salience+.16*s.risk;if(f>bestFocus+1e-12){bestFocus=f;o.focus=i;}
   if(s.hazard&&s.risk>bestRisk+1e-12){bestRisk=s.risk;o.emergency=i;}
  }o.attention=unit(bestFocus);return o;
 }
 // Expiration is not an observed zero. The scheduler exposes unknown
 // state/freshness independently; Reaction drops stale emergency authority.
 void expire(int s){auto&o=obs.at(s);o.known=false;o.hazard=false;o.risk=0;o.salience=0;for(auto&l:lanes.at(s)){l.known=false;l.salience=0;}}
 const Observation& observation(int s)const{return obs.at(s);}
 const Lane& lane(int s,int c)const{return lanes.at(s).at(c);}
};
}

#include "hazard-awareness.hpp"
#include <cassert>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <functional>
using namespace reaction;using namespace reaction::awareness;
struct Sensor{double x,z,risk,magnitude;bool visible=true;};
std::vector<Packet> observe(int id,const Sensor&s){if(!s.visible)return {};return {{id,Sound,s.magnitude,s.x,s.z,s.risk>0,true,s.risk},{id,Flash,s.magnitude*.7,s.x,s.z,s.risk>0,true,s.risk}};}
static std::string show(const Result&r,const Scheduler&s,int tick){std::ostringstream o;o<<std::setprecision(12)<<tick;for(auto p:r.polls)o<<';'<<p.source<<':'<<p.success<<':'<<p.event<<':'<<p.nextDue<<':'<<p.urgency;for(int i=0;i<Sources;i++)o<<'|'<<s.track(i).known<<':'<<s.track(i).attempts<<':'<<s.freshness(i)<<':'<<s.priority(i);return o.str();}
int main(){
 const std::array<Sensor,8>S={{{1,0,.60,.55},{12,0,.60,.55},{4,0,.20,.50},{4,0,.90,.50},{1,0,.09,.18},{15,0,.96,.83},{4,0,.55,.15},{4,0,.55,.95}}};
 Scheduler s(2);std::array<int,8> oneMin{},lateMin{};int total=0;for(int t=0;t<7200;t++){std::vector<Cue> cues;if(t==0)for(int i=0;i<8;i++)cues.push_back({i});int calls=0;auto r=s.advance(t,{},cues,[&](int i){calls++;return observe(i,S[i]);});assert(calls==int(r.polls.size())&&calls<=2);total+=calls;for(auto p:r.polls)(t<3600?oneMin:lateMin)[p.source]++;}
 assert(oneMin[0]>oneMin[1]&&oneMin[3]>oneMin[2]&&oneMin[5]>oneMin[4]&&oneMin[7]>oneMin[6]);assert(s.track(0).habituation>.5);
 std::cout<<"steady_60s_counts near_same_risk="<<oneMin[0]<<" far_same_risk="<<oneMin[1]<<" low_same_range="<<oneMin[2]<<" high_same_range="<<oneMin[3]<<" near_small="<<oneMin[4]<<" distant_significant="<<oneMin[5]<<" low_sensory_magnitude="<<oneMin[6]<<" high_sensory_magnitude="<<oneMin[7]<<"\n";
 std::cout<<"stabilized_second_60s_counts";for(int c:lateMin)std::cout<<' '<<c;std::cout<<"\n";
 std::cout<<"habituation_first_min="<<oneMin[7]<<" second_min="<<lateMin[7]<<" habituation="<<s.track(7).habituation<<"\n";
 for(int i=0;i<8;i++)assert(s.track(i).worstAttemptGap<=s.maxAttemptGap());
 // Discovery, no hidden world read, motion due to observer relocation, changed
 // source only modifies urgency when the query actually runs, event immediately.
 Scheduler d(1);Sensor moving{12,0,.25,.22};int attempted=0,preDue=-1,firstAfter=-1;double before=0,after=0;for(int t=0;t<350;t++){
  std::vector<Cue>c;if(t==0)c={{0}};if(t==25){moving.x=1;moving.risk=.95;moving.magnitude=.95;}
  if(t==20)before=d.priority(0);
  if(t==70)c={{0}}; // global audible cue, independent of poll
  auto r=d.advance(t,{},c,[&](int i){assert(i==0);attempted++;return observe(i,moving);});
  if(t>0&&t<70&&r.polls.size()&&firstAfter<0)firstAfter=t;
  if(t==25)assert(d.track(0).x==12&&d.track(0).severity==.25);
  if(t==69)assert(d.track(0).x==12&&d.track(0).severity==.25);
  if(t==70){assert(r.polls.size()==1&&r.polls[0].event&&r.polls[0].success);assert(d.track(0).x==1&&d.track(0).severity==.95);after=d.priority(0);}
 }assert(firstAfter<0&&after>before);std::cout<<"changed_source_no_hidden_read=true event_immediate_tick=70 urgency "<<before<<" -> "<<after<<" revisit="<<d.cadence(0)<<"\n";
 Scheduler approach(1);Sensor arrival{14,0,.12,.18};std::array<int,2> rates{};for(int t=0;t<7200;t++){if(t==3600)arrival={1,0,.92,.85};auto r=approach.advance(t,{},(t==0||t==3600)?std::vector<Cue>{{0}}:std::vector<Cue>{},[&](int){return observe(0,arrival);});rates[t/3600]+=r.polls.size();}assert(rates[1]>rates[0]*1.8);
 std::cout<<"approaching_source_60s far_minor="<<rates[0]<<" near_significant="<<rates[1]<<"\n";
 Scheduler motion(1);Sensor location{10,0,.50,.55};int pollAt=-1,pollBefore=0;for(int t=0;t<250;t++){Agent a{t>=35?9.:0.,0.};auto r=motion.advance(t,a,t==0?std::vector<Cue>{{0}}:std::vector<Cue>{},[&](int){return observe(0,location);});if(t==0)pollBefore=motion.track(0).nextDue;if(t>0&&!r.polls.empty()&&pollAt<0)pollAt=t;}
 assert(pollAt<pollBefore);std::cout<<"observer_motion moved_due "<<pollBefore<<" -> "<<pollAt<<"\n";
 // Occluded observations hold decaying confidence, do not resolve a source.
 Scheduler lost(1);Reaction rx;Sensor ss{1,0,.90,.9};int expired=-1,newAt=-1;bool held=false,unknown=false;for(int t=0;t<480;t++){ss.visible=t<40||t>=340;
  auto rr=lost.advance(t,{},(t==0||t==40||t==340)?std::vector<Cue>{{0}}:std::vector<Cue>{},[&](int){return observe(0,ss);});for(int i:rr.expired){rx.expire(i);expired=t;}
  rx.step(t,rr.packets,1./60.,true);
  if(t==45){assert(lost.track(0).occluded&&lost.track(0).known&&rx.observation(0).known&&rx.observation(0).risk==.90&&lost.freshness(0)<1);held=true;}
  if(t==260){assert(!lost.track(0).known&&!rx.observation(0).known&&lost.freshness(0)==0);unknown=true;}
  if(t==340){assert(lost.track(0).known&&rx.observation(0).known);newAt=t;}
 }assert(expired>=180&&held&&unknown&&newAt==340);std::cout<<"occlusion held_known=true expired_tick="<<expired<<" rediscovered="<<newAt<<"\n";
 // Overload: all initial cues plus a sustained single-source cue storm.
 // Deterministic even if caller's cue/channel input order changes.
 Scheduler a(1),b(1);int maximum=0;for(int t=0;t<1800;t++){std::vector<Cue>c;if(t==0||t%300==0){for(int i=7;i>=0;i--)c.push_back({i});}else c.push_back({0});auto v=c;std::reverse(v.begin(),v.end());
  auto ar=a.advance(t,{},c,[&](int i){return observe(i,S[i]);});auto br=b.advance(t,{},v,[&](int i){auto pp=observe(i,S[i]);std::reverse(pp.begin(),pp.end());return pp;});
  assert(ar.polls.size()<=1&&show(ar,a,t)==show(br,b,t));}
 for(int i=0;i<8;i++){maximum=std::max(maximum,a.track(i).worstAttemptGap);assert(a.track(i).attempts>0&&a.track(i).worstAttemptGap<=a.maxAttemptGap());}
 int maxCue=0;for(int i=0;i<8;i++)maxCue=std::max(maxCue,a.track(i).worstCueLatency);std::cout<<"max_cue_latency_under_flood_ticks="<<maxCue<<"\n";
 std::cout<<"overload_budget=1 max_gap_ticks="<<maximum<<" bound="<<a.maxAttemptGap()<<" reorder_exact=true all_discovered_serviced=true\n";
 Policy tune; tune.minCheckTicks=4;tune.maxCheckTicks=60;tune.retryTicks=40;tune.freshTicks=100;Scheduler custom(2,tune);int tuneCount=0;for(int t=0;t<3600;t++){auto rr=custom.advance(t,{},t==0?std::vector<Cue>{{0}}:std::vector<Cue>{},[&](int){return observe(0,S[0]);});tuneCount+=rr.polls.size();}assert(tuneCount>oneMin[0]&&custom.maxAttemptGap()==63);std::cout<<"configured_interval_4_to_60 actual_near_60s="<<tuneCount<<" hard_gap_bound="<<custom.maxAttemptGap()<<"\n";
 try{tune.freshTicks=4;Scheduler invalid(2,tune);assert(false);}catch(const std::invalid_argument&){}
 Scheduler no(1);int queried=0;for(int t=0;t<500;t++)no.advance(t,{}, {},[&](int){queried++;return std::vector<Packet>{};});assert(!queried);std::cout<<"undiscovered_queries="<<queried<<"\n";
 try{no.advance(500,{},{{-1}},[](int){return std::vector<Packet>{};});assert(false);}catch(const std::invalid_argument&){};no.advance(500,{}, {},[](int){return std::vector<Packet>{};});std::cout<<"invalid_cue_rejected_before_tick_mutation=true\n";
}

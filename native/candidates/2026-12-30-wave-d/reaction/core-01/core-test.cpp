#include "reaction.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <cstring>
int main(){reaction::Reaction a,b;double initial=0,normal=0;int pulse=0;std::mt19937 rng(109);
 for(int t=0;t<450;t++){std::vector<reaction::Packet>p;
  p.push_back({0,reaction::Sound,.48,-1,2,false,t>=15,0});
  p.push_back({1,reaction::Flash,t==30?.95:.05,1,2,false,t>=31,0});
  p.push_back({2,reaction::Motion,t==45?.96:.05,2,3,false,t>=46,0});
  double shock=(t==90||t==120||t==200)?.96:.03;p.push_back({3,reaction::Sound,shock,0,4,false,t>=210,0});
  if(t>260)p.push_back({4,reaction::Motion,.30,1,5,true,true,.91});
  auto q=p;std::shuffle(q.begin(),q.end(),rng);auto x=a.step(t,p),y=b.step(t,q);
  assert(x.shock==y.shock&&x.attention==y.attention&&x.focus==y.focus&&x.emergency==y.emergency&&x.startle==y.startle);
  if(t==0)initial=a.lane(0,0).salience;if(t==250)normal=a.lane(0,0).salience;
  if(t==30)assert(x.focus==1);if(t==45)assert(x.focus==2);if(t==90||t==200)assert(x.startle);if(t==120)assert(!x.startle);if(t==261)assert(x.emergency==4);
  pulse+=x.startle;
 }
 assert(a.starts==2&&a.refractorySuppressions==1&&normal<initial);
 bool bad=false;try{a.step(450,{{0,0,.2,0,0,false,false,0},{0,0,.3,0,0,false,false,0}});}catch(const std::invalid_argument&){bad=true;}assert(bad);
 bool conflict=false;try{a.step(450,{{2,0,.3,0,0,false,false,0},{2,1,.3,1,0,false,false,0}});}catch(const std::invalid_argument&){conflict=true;}assert(conflict);
 bool dtBad=false;try{a.step(450,{},.025);}catch(const std::invalid_argument&){dtBad=true;}assert(dtBad);
 auto x=a.step(450,{});auto y=b.step(450,{});assert(x.shock==y.shock&&x.emergency==-1&&x.attention>=.045);
 reaction::Reaction age;auto c=age.step(0,{{3,0,.85,1,1,true,false,.9}});auto d=age.step(1,{});assert(c.emergency==3&&d.emergency==-1&&d.attention<c.attention&&d.attention>.045);
 for(int t=2;t<=121;t++)age.step(t,{});assert(!age.observation(3).known);
 printf("ticks=450 deterministic_permuted_packet_order=pass novelty_modal_focus=pass initial_context_salience=%.9f normalised_context_salience=%.9f startle=%d refractory_suppressed=%d malformed_duplicate_transaction=pass emergency_priority=pass fixed_dt_conflicting_metadata_stale_hazard_attention_decay=pass\n",initial,normal,a.starts,a.refractorySuppressions);
}

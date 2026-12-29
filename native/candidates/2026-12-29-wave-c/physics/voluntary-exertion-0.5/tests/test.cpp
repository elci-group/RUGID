#include "rugid/trauma_exertion.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <random>
#include <chrono>
#include <iomanip>
using namespace trauma_exertion;
static long long checks=0;
#define CHECK(x) do{++checks;assert(x);}while(0)
using clock_t0=std::chrono::steady_clock;
void compare(const State&a,const State&b){CHECK(a==b);CHECK(checkpoint(a)==checkpoint(b));}
void csvhead(std::ofstream&o){o<<"scenario,seconds,effort,readiness,central,peripheral,pcr,glycogen,exchange,activation,remodel,slow_activation,fast_activation,demand,oxidative,phosphagen,glycolytic,unserved\n";}
void write(std::ofstream&o,const char*name,I effort,const Result&r){
 I pcr=0,gly=0,ex=0,dm=0,ox=0,pc=0,gl=0,un=0;
 for(int i=0;i<3;++i){auto&p=r.state.pool[i];auto&f=r.flux[i];pcr+=mul(presets[i].weight,p.phosphagen);gly+=mul(presets[i].weight,p.glycogen);ex+=mul(presets[i].weight,p.exchange);dm+=f.demand;ox+=f.oxidative;pc+=f.phosphagen;gl+=f.glycolytic;un+=f.unserved;}
 o<<name<<","<<r.state.tick/10.<<","<<effort/double(Q)<<","<<r.readiness/double(Q)<<","<<r.state.centralFatigue/double(Q)<<","<<r.peripheral/double(Q)<<","<<pcr/double(Q)<<","<<gly/double(Q)<<","<<ex/double(Q)<<","<<r.meanRecruitment/double(Q)<<","<<r.state.remodelling/double(Q)<<","<<r.state.pool[0].activation/double(Q)<<","<<r.state.pool[2].activation/double(Q)<<","<<dm<<","<<ox<<","<<pc<<","<<gl<<","<<un<<"\n";
}
Result exercise(State&s,I e,Motion mode, Context c={}){
 auto r=advance(s,{e,mode},c);CHECK(validState(r.state));CHECK(r.readiness>=0&&r.readiness<=Q);
 for(int i=0;i<3;++i){CHECK(r.flux[i].valid());auto&f=r.flux[i];auto&x=r.state.pool[i];auto&y=s.pool[i];
 CHECK(x.phosphagen==y.phosphagen-f.pcrSpent+f.pcrRestored);CHECK(x.glycogen==y.glycogen-f.glySpent+f.glyRestored);CHECK(x.exchange==y.exchange+f.exchangeProduced-f.exchangeUsed);}
 s=r.state;return r;
}
int main(){
 State s;CHECK(readout(s)==Q);
 // Recruitment ordering on fresh voluntary exercise cohorts, not anatomical force.
 for(I e:{100000,350000,800000}){State a;for(int k=0;k<100;++k)exercise(a,e,Motion::Shorten);CHECK(a.pool[0].activation>=a.pool[1].activation&&a.pool[1].activation>=a.pool[2].activation);}
 std::ofstream o("proof/exercise-traces.csv");csvhead(o);
 // 10 s brief fictional burst + 120 s rest; 30-minute moderate exercise + 30-minute rest.
 // These are engineering scenario inputs, not prescribed workouts or human calibration.
 State burst,endurance,steady,interval;
 Result b,a,rested;
 for(int k=0;k<1300;++k){I e=k<100?900000:0;b=exercise(burst,e,Motion::Shorten);if(k%5==0||k==99||k==1299)write(o,"brief",e,b);if(k==99)a=b;}
 CHECK(a.state.centralFatigue<100000);CHECK(a.peripheral>a.state.centralFatigue);CHECK(b.readiness>a.readiness);
 auto burstEnd=a,burstRest=b;
 for(int k=0;k<36000;++k){I e=k<18000?460000:0;b=exercise(endurance,e,Motion::Shorten);if(k%50==0||k==17999||k==35999)write(o,"sustained",e,b);if(k==17999)a=b;}
 CHECK(a.state.centralFatigue>burstEnd.state.centralFatigue);CHECK(a.state.pool[0].glycogen<burstEnd.state.pool[0].glycogen);CHECK(b.readiness>a.readiness);
 auto endEnd=a,endRest=b;
 for(int k=0;k<1800;++k){I e=k<600?520000:0;auto r=exercise(steady,e,Motion::Hold);if(k%10==0||k==599)write(o,"continuous",e,r);I ee=k<600&&(k/50)%2==0?520000:0;auto rr=exercise(interval,ee,Motion::Hold);if(k%10==0||k==599)write(o,"intermittent",ee,rr);}
 // Distinct time courses under otherwise same exercise demand; rest intervals reduce exposure.
 CHECK(interval.centralFatigue<steady.centralFatigue);CHECK(interval.pool[0].glycogen>=steady.pool[0].glycogen);
 State normal,resourceLimited;for(int k=0;k<100;++k){exercise(normal,850000,Motion::Shorten);exercise(resourceLimited,850000,Motion::Shorten);}
 Context c{};c.nutrition=250000;c.wake=400000;c.hydration=650000;c.sleeping=false;
 for(int k=0;k<1200;++k){exercise(normal,0,Motion::Hold);exercise(resourceLimited,0,Motion::Hold,c);}
 CHECK(normal.pool[2].phosphagen>=resourceLimited.pool[2].phosphagen);CHECK(normal.pool[0].glycogen>=resourceLimited.pool[0].glycogen);
 // No involuntary command during sleep; read-only recovery state remains bounded.
 Context sleeping{};sleeping.sleeping=true;auto sl=exercise(normal,900000,Motion::Shorten,sleeping);CHECK(sl.meanRecruitment==0&&sl.asleep);
 // Bench passive path no active "ligament force" and no tissue failure.
 auto z=bench(0,0,Q/2),g=bench(Q/2,Q/2,Q/2),p=bench(0,Q/2,Q/2);CHECK(z.total==0&&p.activeSeries==0&&p.passiveRestraint>0);CHECK(g.total==g.activeSeries+g.passiveRestraint);
 // Randomized input, persistence, conservation, parallelism and rollback on invalid command.
 constexpr int N=192;std::vector<State> one(N),four(N),eight(N);
 std::vector<Command> commands(N);std::vector<Context> contexts(N);rugid_submacro::Pool p1(1),p4(4),p8(8);
 std::mt19937 rng(1905);std::uint64_t crc=0;int checkpoints=0;
 for(int t=0;t<480;++t){for(int i=0;i<N;++i){commands[i]={I(rng()%1000001),Motion(rng()%3)};contexts[i].conditioning=rng()%1000001;contexts[i].supply=500000+rng()%500001;contexts[i].hydration=600000+rng()%400001;contexts[i].nutrition=500000+rng()%500001;contexts[i].wake=500000+rng()%500001;contexts[i].heat=rng()%500001;contexts[i].sleeping=(rng()%53)==0;}
 auto f=tick(one,commands,contexts,p1);auto g=tick(four,commands,contexts,p4);auto h=tick(eight,commands,contexts,p8);
 for(int i=0;i<N;++i){compare(one[i],four[i]);compare(one[i],eight[i]);CHECK(f[i].readiness==g[i].readiness&&g[i].readiness==h[i].readiness);for(int j=0;j<3;++j)CHECK(f[i].flux[j].valid());}
 if(t%40==0){for(int i=0;i<N;++i){auto bb=checkpoint(one[i]);compare(one[i],restore(bb));crc^=hash(bb,bb.size());++checkpoints;}}
 }
 auto prior=four;commands[N/2].effort=Q+1;bool caught=false;try{tick(four,commands,contexts,p4);}catch(const std::invalid_argument&){caught=true;}CHECK(caught&&four==prior);
 auto bb=checkpoint(one[0]);auto bad=bb;bad[23]^=1;caught=false;try{restore(bad);}catch(const std::invalid_argument&){caught=true;}CHECK(caught);
 CHECK(bb.size()==192);
 std::cout<<"CHECKS "<<checks<<" PARALLEL_STATES "<<N*480<<" RESTORED "<<checkpoints<<" CHECKPOINT_BYTES "<<bb.size()<<" CHECKPOINT_XOR "<<crc<<"\n";
 std::cout<<std::fixed<<std::setprecision(6)<<"BRIEF end readiness "<<burstEnd.readiness/double(Q)<<" central "<<burstEnd.state.centralFatigue/double(Q)<<" peripheral "<<burstEnd.peripheral/double(Q)<<" after rest "<<burstRest.readiness/double(Q)<<"\n"
 <<"SUSTAINED end readiness "<<endEnd.readiness/double(Q)<<" central "<<endEnd.state.centralFatigue/double(Q)<<" peripheral "<<endEnd.peripheral/double(Q)<<" after rest "<<endRest.readiness/double(Q)<<"\n";
}

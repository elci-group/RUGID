#include "contingency-reference.cpp"
#include "scheduler.hpp"
#include <iomanip>
struct Agent {
 const uint32_t id;
 const unsigned who;
 World live,observed,approachWorld;
 const World*query;
 ri::Floor floor;
 std::function<float(V)> field;
 ri::GroundControl policy;
 BalanceWalker w;std::unique_ptr<BalanceWalker> ahead;
 int predictedTrigger=-1,aheadTicks=0,forecastBase=0,rr=0;
 uint64_t generation=1,worker=0,invalidatedWork=0;
 std::array<std::unique_ptr<Branch>,4> jobs;
 std::array<antix::Ticket,4> tickets{};
 Outcome o=Outcome::Pending,answer;
 int trigger=-1,selected=-1,finish=-1,hold=0,checked=0,exact=0;
 int cancellations=0,staleReject=0,maxGap=0,lastGrant=-1;
 bool done=false,guard=false, unexpected=false;
 std::unique_ptr<CRoute> route;
 std::unique_ptr<Progress> actual;
 double minGap=1e3;
 uint64_t verts=0;
 Agent(uint32_t i,unsigned model,Outcome out):id(i),who(model),live(scenario(Outcome::Pending)),observed(live),approachWorld(observed),query(&live),floor([this](double x,double z){return query->floor(x,z);}),field([this](V p){return float(floor(p.x,p.z));}),policy(groundPolicy()),w(model,model%2,floor,policy,field),ahead(std::make_unique<BalanceWalker>(w)),answer(out){}
 ri::GroundControl groundPolicy(){ri::GroundControl p;p.expected=floor;return p;}
 // Genuine new observed revision: invalidate all copied tickets and old branch work immediately.
 void revise(int t){
  ++generation;++cancellations;invalidatedWork=worker;
  for(auto &j:jobs)j.reset();
  tickets={};ahead=std::make_unique<BalanceWalker>(w);approachWorld=observed;forecastBase=t;aheadTicks=0;predictedTrigger=-1;rr=0;
 }
 bool work(int t){
  if(done||o!=Outcome::Pending)return false;
  const auto before=fingerprint(0,w);
  if(predictedTrigger<0){
   if(aheadTicks>=500)return false;
   {QueryScope scope(query,&approachWorld);ahead->step({approachIntent},stepDt);}
   ++aheadTicks;
   if(ahead->sample().state.root.z>=triggerZ){
    predictedTrigger=forecastBase+aheadTicks;
    for(int i=0;i<4;i++)jobs[i]=std::make_unique<Branch>(i,predictedTrigger,generation,*ahead);
   }
  }else{
   int pick=-1;
   for(int i=0;i<4;i++){int c=(rr+i)%4;if(!jobs[c]->ticket.ready){pick=c;rr=(c+1)%4;break;}}
   if(pick<0)return false;
   jobs[pick]->advance(query,t);
   if(jobs[pick]->ticket.ready)tickets[pick]=jobs[pick]->ticket;
  }
  assert(before==fingerprint(0,w)&&query==&live);
  ++worker;
  maxGap=std::max(maxGap,t-lastGrant);lastGrant=t;
  return true;
 }
 void step(int t,Frame&fr){
  if(done)return;
  auto before=fingerprint(0,w);
  if(o==Outcome::Pending&&w.sample().state.root.z>=triggerZ){
   o=answer;trigger=t;live=scenario(o,unexpected);observed=live;
   auto choice=antix::chooseContinuation(tickets,{o,generation,before,sceneKey(observed),t});
   if(choice){
    selected=*choice;route=std::make_unique<CRoute>(jobs[selected]->initial);
    actual=std::make_unique<Progress>(w);
   }else {guard=true;if(cancellations||unexpected)staleReject++;}
  }
  bool end=false;
  if(o==Outcome::Pending)w.step({approachIntent},stepDt);
  else if(route&&!guard)end=actual->advance(live,observed,*route,w);
  else{w.step({P{}},stepDt);++hold;}
  if(actual&&actual->ticks>0&&actual->ticks<=int(jobs[selected]->states.size())){
   checked++;exact+=jobs[selected]->states[actual->ticks-1]==fingerprint(0,w);
  }
  auto pose=w.pose();fr.eye=pose.root+V{0,1,2};std::vector<V>pts;
  teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(fr,pose,who,true);teef_human::taskSurfaceAudit=nullptr;
  assert(teef_human::groundAudit.valid);verts+=pts.size();
  for(auto b:live.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}minGap=std::min(minGap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}
  if(end||hold>=120){done=true;if(actual&&actual->feasible)finish=t;}
 }
};
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):0;bool reversed=argc>2&&atoi(argv[2]);if(mode<0||mode>2)return 2;
 assert(teef_human::load());std::vector<std::unique_ptr<Agent>> agents;
 // Independent fictional processing bays, same source rig and distinct observations.
 for(uint32_t id=1;id<=4;id++)agents.push_back(std::make_unique<Agent>(id,8,id%2?Outcome::Success:Outcome::Failure));
 agents[3]->unexpected=mode==2;
 std::vector<antix::Worker> workers={{1,2},{2,1},{3,1},{4,1}};if(reversed)std::reverse(workers.begin(),workers.end());
 antix::Broker broker(workers,mode==1?16:108,mode==1?8:36);
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 std::ofstream f("ticks.csv");f<<"tick,total,agent1,agent2,agent3,agent4,h1,h2,h3,h4\n";
 int maxWork=0,t=0;uint64_t total=0;
 for(;t<1800;t++){
  // Observed metadata revision, unchanged geometry: old branch generation is not eligible.
  if(mode==2&&t==65)agents[1]->revise(t);
  std::array<uint64_t,4> before;for(int i=0;i<4;i++)before[i]=fingerprint(0,agents[i]->w);
  auto a=broker.run([&](uint32_t id){return agents.at(id-1)->work(t);});
  for(int i=0;i<4;i++)assert(before[i]==fingerprint(0,agents[i]->w));
  total+=a.total;maxWork=std::max(maxWork,int(a.total));
  for(auto &ag:agents)ag->step(t,*fr);
  f<<t<<','<<a.total;for(auto v:a.assigned)f<<','<<v;for(auto &ag:agents)f<<','<<fingerprint(0,ag->w);f<<'\n';
  if(std::all_of(agents.begin(),agents.end(),[](auto&a){return a->done;}))break;
 }
 std::cout<<"mode="<<mode<<" total_work="<<total<<" max_work="<<maxWork<<" ticks="<<t+1<<"\n";
 for(auto& ag:agents){auto &a=*ag;std::cout<<"id="<<a.id<<" outcome="<<outcomeName(a.answer)<<" trigger="<<a.trigger<<" selected="<<a.selected<<" finish="<<a.finish<<" hold="<<a.hold<<" work="<<a.worker<<" max_gap="<<a.maxGap<<" cancelled="<<a.cancellations<<" invalidated_work="<<a.invalidatedWork<<" rejected="<<a.staleReject<<" exact="<<a.exact<<" checked="<<a.checked<<" generation="<<a.generation<<" verts="<<a.verts<<" mesh_gap="<<a.minGap<<"\n";if(a.minGap<=0||a.checked!=a.exact)return 3;}
}

#define main prior_antix_main
#include "prior.cpp"
#undef main
#include "cadence.hpp"
#include "contingency.hpp"
#include <chrono>
using antix::Outcome;
static constexpr double triggerZ=1.65;
static constexpr P endPoint{0,0,8.4};
static constexpr P approachIntent{0,0,.78};
static constexpr int branchHorizon=1200;
static bool enableMulti=true,denyGaze=false;
static void multiStep(BalanceWalker&w,ri::Intent intent,double dt){
 MultiRequest r;const auto&s=w.sample().state;const auto&m=w.multiState();
 if(enableMulti&&s.root.z>.38){
  r.enabled=true;auto p=w.pose();bool moving=intent.velocity.flat()>.12;
  r.epoch=s.root.z>3.0?2:1;r.inspectSide=r.epoch==1?0:1;int side=r.inspectSide,other=1-side;bool fresh=m.epoch!=r.epoch;
  r.inspectWrist=(fresh||m.inspectTicks<18)&&moving&&!denyGaze;r.gesture=(fresh||m.gestureTicks<30)&&moving&&(s.root.z>.58);
  r.arm[side]=r.inspectWrist?1.:0.;r.arm[other]=r.gesture?.90:0.;
  r.curl[side]=r.inspectWrist?.35:.18;r.curl[other]=r.gesture?.75:.18;
  r.gazeKnown=!denyGaze;
  // Active near-field goal is the current accepted wrist, not a future or hidden waypoint.
  if(r.inspectWrist&&m.arm[side]>.50)r.gazeWorld=p.arms[side][2]+p.forward*.035f;
  else {auto d=rv(intent.velocity);if(d.length()<.05f)d=p.forward;r.gazeWorld=p.neck+Y*.13f+d.normal()*1.5f;}
 }
 w.step(intent,dt,SenseAvailability{},r);
}

World scenario(Outcome outcome,bool unexpected=false){
 World w(2);w.objects={{0,5.05,.12,.18,.5}};
 // Test passage. A request resolves to a clear portal or closed right-side collider.
 // This is fixture actuation state, not a motorized door model.
 if(outcome!=Outcome::Success)w.objects.push_back({enableMulti?-1.55:1.55,4.68,1.04,.12,.65});
 if(unexpected)w.objects.push_back({enableMulti?1.55:-1.55,4.68,1.04,.12,.65});
 return w;
}
uint64_t sceneKey(const World&w){uint64_t h=mix(0,w.variant);for(auto b:w.objects)for(double x:{b.x,b.z,b.hx,b.hz,b.h})h=mix(h,bits(x));return h;}
struct CRoute{
 Planner plan;P goal;bool possible=true;int stage=0,lane;
 CRoute(World& w,P root,int c):goal{c?1.4:-1.4,0,5.55},lane(c){possible=plan.replan(w,root,goal);}
 P command(World&w,P root){
  if(stage==0&&(root-goal).flat()<.18){stage=1;goal=endPoint;possible=plan.replan(w,root,goal);}
  return possible?plan.command(w,root,goal):P{};
 }
};
struct Progress{
 bool feasible=false,blocked=false;int ticks=0,stagnant=0;uint64_t hash=14695981039346656037ull,priorRejected;P prior{};double effort=0,gap=1e3;
 explicit Progress(const BalanceWalker&w):priorRejected(w.rejected),prior(w.sample().state.root){}
 bool advance(World&physical,World&known,CRoute&r,BalanceWalker&w){
  P desire=r.command(known,w.sample().state.root);if(!r.possible){blocked=true;return true;}
  multiStep(w,{desire},stepDt);const auto&s=w.sample().state;++ticks;hash=fingerprint(hash,w);
  effort+=(s.root-prior).len()+.1*s.velocity.flat()*s.velocity.flat()*stepDt;
  for(auto b:physical.objects)gap=std::min(gap,physical.distance(s.root,b));
  stagnant=(s.root-prior).flat()<.00015?stagnant+1:0;prior=s.root;
  if(gap<.60||w.rejected!=priorRejected||stagnant>90){blocked=true;return true;}
  if(r.stage==1&&(s.root-endPoint).flat()<.15){feasible=true;return true;}return ticks>=branchHorizon;
 }
};
struct Branch {
 World frozen;BalanceWalker w;CRoute initial,route;Progress progress;
 antix::Ticket ticket;int readyTick=-1;std::vector<uint64_t> states;
 Branch(int id,int triggerTick,uint64_t g,const BalanceWalker&snapshot):frozen(scenario(id<2?Outcome::Success:Outcome::Failure)),w(snapshot),initial(frozen,w.sample().state.root,id%2),route(initial),progress(w){
  ticket.id=id;ticket.outcome=id<2?Outcome::Success:Outcome::Failure;ticket.generation=g;ticket.triggerTick=triggerTick;ticket.triggerState=fingerprint(0,w);ticket.sceneKey=sceneKey(frozen);
 }
 void advance(const World*&query,int tick){
  if(ticket.ready)return;QueryScope scope(query,&frozen);
  int priorTicks=progress.ticks;bool finished=progress.advance(frozen,frozen,route,w);if(progress.ticks>priorTicks)states.push_back(fingerprint(0,w));
  if(finished){
   ticket.ready=true;ticket.feasible=progress.feasible;ticket.finishTicks=progress.ticks;ticket.effort=progress.effort;readyTick=tick;
  }
 }
};
const char*outcomeName(Outcome o){return o==Outcome::Success?"success":o==Outcome::Failure?"failure":"pending";}
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):0;unsigned who=argc>2?atoi(argv[2]):8;
 if(mode<0||mode>8||who>9)return 2;enableMulti=mode!=7;denyGaze=mode==8;assert(teef_human::load());
 // 0 open, 1 closed, 2 unexpected blockage, 3 insufficient worker budget,
 // 4 closed reactive control, 5 open reactive control.
 const bool reactive=mode==4||mode==5,starved=mode==3;
 const Outcome expected=(mode==0||mode==3||mode==5||mode==6||mode==7||mode==8)?Outcome::Success:Outcome::Failure;
 World live=scenario(Outcome::Pending),observed=live;const World*query=&live;
 ri::Floor floor=[&](double x,double z){return query->floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};
 ri::GroundControl policy;policy.expected=floor;BalanceWalker w(who,who%2,floor,policy,field);
 World approachWorld=observed;BalanceWalker ahead=w;int aheadTicks=0,predictedTrigger=-1;std::vector<uint64_t> prefix;
 std::array<std::unique_ptr<Branch>,4> jobs;std::array<antix::Ticket,4> tickets{};int rr=0;
 antix::Cadence cadence;uint64_t generation=1;int branch=-1,triggerTick=-1,branchTick=-1,finishTick=-1,holdTicks=0,workerTicks=0,maxWorker=0,reviewCount=0;bool guardHold=false,stale=false;int checked=0,verified=0,invalidations=0;uint64_t observedRev=1;double gapMin=1e3,minimumTransitionSpeed=1e3;uint64_t verts=0;
 std::unique_ptr<CRoute> route;std::unique_ptr<Progress> actual;
 std::ofstream ev("branches.csv"),tr("live.csv");int concurrent=0,dualActive=0;double maxEye=0,maxHead=0,maxPosture=0,maxWrist=0;uint64_t eyeChanged=0,nonEyeChanged=0;bool eyeWitness=false,handWitness=false,captured[3]{};uint64_t handChanged[2]{},handNonTarget[2]{};ev<<"id,outcome,lane,ready_tick,trigger_tick,feasible,forecast_ticks,forecast_hash,scene_key,trigger_state\n";tr<<std::setprecision(17)<<"tick,outcome,branch,x,y,z,vx,vz,speed,review,worker_steps,ready_count,pose_hash,branch_hash,held,mesh_gap,forecast_state,forecast_match,observed_revision,arm0,arm1,curl0,curl1,head_yaw,head_pitch,eye_yaw,eye_pitch,posture,inspect_ticks,gesture_ticks,gaze_error,allowance,com_x,com_z,epoch,inspect_side,completed_inspect,completed_gesture,planted0,planted1,load0,load1\n";
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 Outcome o=Outcome::Pending;
 for(int t=0;t<1800;t++){
  auto stateBefore=fingerprint(0,w);int used=0;
  const bool approach=o==Outcome::Pending;
  // Incremental, round-robin shadow jobs: 24 simulated ticks max per live tick, never advancing live Kr.
  if(approach&&!reactive){
   int budget=starved?1:24;
   while(used<budget&&predictedTrigger<0){
    QueryScope scope(query,&approachWorld);multiStep(ahead,{approachIntent},stepDt);++aheadTicks;++used;prefix.push_back(fingerprint(0,ahead));
    if(ahead.sample().state.root.z>=triggerZ){predictedTrigger=aheadTicks;for(int id=0;id<4;id++)jobs[id]=std::make_unique<Branch>(id,predictedTrigger,generation,ahead);}
    if(aheadTicks>=500&&predictedTrigger<0)break;
   }
   while(used<budget&&predictedTrigger>=0){
    int selected=-1;for(int i=0;i<4;i++){int id=(rr+i)%4;if(!jobs[id]->ticket.ready){selected=id;rr=(id+1)%4;break;}}
    if(selected<0)break;auto&j=*jobs[selected];j.advance(query,t);++used;
    if(j.ticket.ready){tickets[selected]=j.ticket;ev<<selected<<','<<outcomeName(j.ticket.outcome)<<','<<selected%2<<','<<j.readyTick<<','<<j.ticket.triggerTick<<','<<j.ticket.feasible<<','<<j.ticket.finishTicks<<','<<j.progress.hash<<','<<j.ticket.sceneKey<<','<<j.ticket.triggerState<<'\n';}
   }
  }
  assert(stateBefore==fingerprint(0,w)&&query==&live);
  workerTicks+=used;maxWorker=std::max(maxWorker,used);
  // The outcome is received at the first real trigger state, not read from a forecast.
  if(approach&&w.sample().state.root.z>=triggerZ){
   triggerTick=t;o=expected;live=scenario(o,mode==2);observed=live;++observedRev;
   if(!reactive){
    auto choice=antix::chooseContinuation(tickets,{o,generation,stateBefore,sceneKey(observed),t});
    if(choice){branch=*choice;route=std::make_unique<CRoute>(jobs[branch]->initial);actual=std::make_unique<Progress>(w);branchTick=t;}
    else guardHold=true;
   }
  }
  // 0.2 cadence still regulates local attention; prepared conditional continuations do not
  // initiate another search when their already modeled outcome becomes observable.
  if(mode==6&&t==300){live=scenario(Outcome::Failure);observed=live;++observedRev;stale=true;}
  auto s0=w.sample().state;bool late=s0.swing>=0&&s0.phase>=.5&&s0.phase<=.9;
  auto p=cadence.update(t,{observedRev,o==Outcome::Pending?.35:.65,guardHold?1.:0.,0.,0.,late});reviewCount+=p.kind!=antix::Review::None;
  // Active contingency checks only use accepted observation and already simulated state.
  // Stale route cannot be re-used as authority; safe hold while no newly eligible continuation exists.
  if(route&&!reactive&&!guardHold&&(sceneKey(observed)!=tickets[branch].sceneKey||(stale&&p.kind!=antix::Review::None))){guardHold=true;++invalidations;}
  if(reactive&&o!=Outcome::Pending&&branch<0&&p.kind==antix::Review::Strategic&&p.revision==2){
   // Control waits for ordinary 0.2 cue-processing gate, then searches the now-observed scene.
   auto d=antix::estimate(2,{2400,1200,false},[&](int c,int n){
    World frozen=observed;QueryScope scope(query,&frozen);BalanceWalker fork=w;CRoute r(frozen,fork.sample().state.root,c);Progress m(fork);
    for(int i=0;i<n;i++)if(m.advance(frozen,frozen,r,fork))break;
    return antix::Estimate{c,m.ticks,m.feasible?Status::Feasible:m.blocked?Status::Blocked:Status::Horizon,m.hash,2,fork.sample().state.root.z,m.effort,m.gap};
   });if(d.preference){branch=*d.preference+(o==Outcome::Failure?2:0);route=std::make_unique<CRoute>(observed,w.sample().state.root,branch%2);actual=std::make_unique<Progress>(w);branchTick=t;}else guardHold=true;
  }
  bool stopped=false;
  if(o==Outcome::Pending)multiStep(w,{approachIntent},stepDt);
  else if(route&&!guardHold)stopped=actual->advance(live,observed,*route,w);
  else {multiStep(w,{P{}},stepDt);++holdTicks;}
  auto s=w.sample().state;uint64_t cached=0;bool same=false;
  if(route&&!reactive&&!guardHold&&actual&&actual->ticks>0){auto&st=jobs[branch]->states;if(actual->ticks<=int(st.size())){cached=st[actual->ticks-1];same=cached==fingerprint(0,w);++checked;verified+=same;stale|=!same;}}
  if(triggerTick>=0&&t>=triggerTick&&t<triggerTick+10)minimumTransitionSpeed=std::min(minimumTransitionSpeed,s.velocity.flat());
  if(o==Outcome::Pending&&!reactive&&t<int(prefix.size()))assert(prefix[t]==fingerprint(0,w)); // exact unchanged approach
  auto pose=w.pose();fr->eye=pose.root+V{0,1,2};std::vector<V>pts;teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*fr,pose,who,true);teef_human::taskSurfaceAudit=nullptr;assert(teef_human::groundAudit.valid);verts+=pts.size();
  const auto&m=w.multiState();auto&bal=w.balancePhysical();
  const auto&resolved=teef_human::resolvedNativePose;
  if(m.enabled){
   dualActive+=m.arm[0]>.55&&m.arm[1]>.55&&s.velocity.flat()>.2;
   concurrent+=m.arm[0]>.55&&m.arm[1]>.55&&s.velocity.flat()>.2&&(fabs(m.neckYaw)+fabs(m.neckPitch)>.05)&&(fabs(m.ocularYaw)+fabs(m.ocularPitch)>.05);
   maxEye=std::max(maxEye,hypot(m.ocularYaw,m.ocularPitch));maxHead=std::max(maxHead,hypot(m.neckYaw,m.neckPitch));maxPosture=std::max(maxPosture,fabs(m.posture));
   for(int k=0;k<2;k++){int j=teef_human::population[who].seg[1].a.x<0?1+21*k:22-21*k;auto&seg=teef_human::population[who].seg;auto&links=teef_human::turnActualLinks;auto a=links[j].at(seg[j].a),e=links[j+1].at(seg[j+2].a);maxWrist=std::max(maxWrist,double(fabsf((e-a).length()-(resolved.arms[k][2]-resolved.arms[k][0]).length())));}
   if(getenv("MULTI_CAPTURE")&&m.epoch>=1&&m.epoch<=2&&!captured[m.epoch]&&m.arm[0]>.7&&m.arm[1]>.7&&s.velocity.flat()>.3){
    captured[m.epoch]=true;Screen screen;Planner empty;std::vector<unsigned char> rgb(1280*720*3);teef_human::contactAuditOnly=false;
    screen.render(live,route?route->plan:empty,pose,who,endPoint,rgb);
    std::string cmd="ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -i - -frames:v 1 -q:v 3 epoch"+std::to_string(m.epoch)+".jpg";
    FILE*pipe=popen(cmd.c_str(),"w");assert(pipe);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());assert(pclose(pipe)==0);
    std::cerr<<"capture epoch="<<m.epoch<<" tick="<<t<<" texmat="<<screen.samples<<" rays="<<screen.rays<<"\n";
   }
   if(!handWitness&&m.arm[0]>.55&&m.arm[1]>.55&&m.curl[0]>.25&&m.curl[1]>.25){
    const auto&person=teef_human::population[who];const auto&mesh=person.lod[0];
    for(int side=0;side<2;side++){auto alt=pose;alt.multiCurl[side]=0;std::vector<V> other;teef_human::taskSurfaceAudit=&other;teef_human::draw(*fr,alt,who,true);teef_human::taskSurfaceAudit=nullptr;assert(other.size()==pts.size());int j=person.seg[1].a.x<0?1+21*side:22-21*side;
     for(unsigned i=0;i<pts.size();i++)if((pts[i]-other[i]).length()>1e-7f){bool owned=false;for(int k=0;k<4;k++)owned|=mesh.v[i].weight[k]&&mesh.v[i].joint[k]>=j+6&&mesh.v[i].joint[k]<=j+20;if(owned)handChanged[side]++;else handNonTarget[side]++;}
    }handWitness=true;
   }
   if(!eyeWitness&&hypot(m.ocularYaw,m.ocularPitch)>.12){
    // Actual native source-vertex ocular A/B with everything else held exactly.
    auto alt=pose;alt.multiEye=false;std::vector<V> other;teef_human::taskSurfaceAudit=&other;teef_human::draw(*fr,alt,who,true);teef_human::taskSurfaceAudit=nullptr;
    assert(other.size()==pts.size());const auto&eyes=teef_human::multiEyes(who,0);assert(eyes.valid);
    for(unsigned i=0;i<pts.size();i++)if((pts[i]-other[i]).length()>1e-7f){if(eyes.tags[i])eyeChanged++;else nonEyeChanged++;}
    eyeWitness=true;
   }
  }
  double gap=1e3;for(auto b:live.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}gap=std::min(gap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}gapMin=std::min(gapMin,gap);
  int ready=0;for(auto&a:tickets)ready+=a.ready;
  tr<<t<<','<<outcomeName(o)<<','<<branch<<','<<s.root.x<<','<<s.root.y<<','<<s.root.z<<','<<s.velocity.x<<','<<s.velocity.z<<','<<s.velocity.flat()<<','<<(int)p.kind<<','<<used<<','<<ready<<','<<fingerprint(0,w)<<','<<(actual?actual->hash:0)<<','<<(o!=Outcome::Pending&&(!route||guardHold))<<','<<gap<<','<<cached<<','<<same<<','<<observedRev<<','<<m.arm[0]<<','<<m.arm[1]<<','<<m.curl[0]<<','<<m.curl[1]<<','<<m.neckYaw<<','<<m.neckPitch<<','<<m.ocularYaw<<','<<m.ocularPitch<<','<<m.posture<<','<<m.inspectTicks<<','<<m.gestureTicks<<','<<m.gazeError<<','<<m.allowance<<','<<bal.com.x<<','<<bal.com.z<<','<<m.epoch<<','<<m.inspectSide<<','<<m.completedInspection<<','<<m.completedGesture<<','<<s.feet[0].planted<<','<<s.feet[1].planted<<','<<w.physical().soleLoad[0]<<','<<w.physical().soleLoad[1]<<'\n';
  if(stopped||holdTicks>=120){if(actual&&actual->feasible)finishTick=t;break;}
 }
 int ready=0;for(auto&a:tickets)ready+=a.ready;
 bool exact=branch>=0&&!reactive&&actual&&jobs[branch]&&actual->hash==jobs[branch]->progress.hash&&actual->ticks==jobs[branch]->progress.ticks;
 std::cout<<"mode="<<mode<<" outcome="<<outcomeName(o)<<" trigger="<<triggerTick<<" predicted_trigger="<<predictedTrigger<<" branch_tick="<<branchTick<<" branch="<<branch<<" finish="<<finishTick<<" ready="<<ready<<" worker_ticks="<<workerTicks<<" max_worker="<<maxWorker<<" hold_ticks="<<holdTicks<<" exact="<<exact<<" min_transition_speed="<<minimumTransitionSpeed<<" mesh_vertices="<<verts<<" min_mesh_gap="<<gapMin<<" cognitive_reviews="<<reviewCount<<" forecast_ticks_checked="<<checked<<" forecast_ticks_exact="<<verified<<" invalidations="<<invalidations<<" dual_active="<<dualActive<<" all_concurrent="<<concurrent<<" inspect="<<w.multiState().inspectTicks<<" gesture="<<w.multiState().gestureTicks<<" completed_inspect="<<w.multiState().completedInspection<<" completed_gesture="<<w.multiState().completedGesture<<" max_eye="<<maxEye<<" max_head="<<maxHead<<" max_posture="<<maxPosture<<" wrist_distance_error="<<maxWrist<<" eye_changed="<<eyeChanged<<" non_eye_changed="<<nonEyeChanged<<" finger_left_vertices="<<handChanged[0]<<" finger_right_vertices="<<handChanged[1]<<" finger_non_target="<<handNonTarget[0]+handNonTarget[1]<<"\n";
 return gapMin>0?0:3;
}

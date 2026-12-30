#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "task3.hpp"
#include "reaction.hpp"
#include "hazard-awareness.hpp"
#include <cassert>
#include <iomanip>
#include <fstream>
#include <cstdio>
#include <cstring>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;
using Stage=work011::Stage; using Ev=work011::Event;
static constexpr float bayDt=1.f/60;
enum State{Queued,Air,Deck,Clamped,Belt,Drop,Caught};
const char* names[]={"queued","fall","obstruction","held","conveyor","discharge","caught"};
struct Piece{work011::Station geom;V centre{},vel{};State state=Queued;int taps=0,dropTick=-1,hitTick=-1,gripTick=-1,releaseTick=-1,catchTick=-1;float maxAir=0,maxHold=0,slide=0;};
// Overlap of the parcel OBB and the protected work volume in chute-local axes.
static bool obstructs(const Piece& b){
 if(b.state==Queued)return false;
 auto &g=b.geom;V d=b.centre-g.start;float x=d.dot(g.right),z=d.dot(g.forward);
 return std::abs(x)<=.41f+g.half.x && z-g.half.z<=.288f && z+g.half.z>=-.24f
    && b.centre.y+g.half.y>=.05f && b.centre.y-g.half.y<=3.15f;
}
struct MeshWitness{std::unique_ptr<Park> park=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});std::vector<V> pts;double gaps[2]{};uint64_t vertices=0,good=0;double worst=0;V head{};bool read(const teef_char::BodyPose&p,bool check){
 using namespace teef_human;f->eye=p.root+V{1,1,2};pts.clear();taskSurfaceAudit=&pts;contactAuditOnly=true;draw(*f,p,8,true);taskSurfaceAudit=nullptr;contactAuditOnly=false;assert(groundAudit.valid&&pts.size()==population[8].lod[0].v.size());head=walkAudit.headPoint;vertices+=pts.size();if(!check)return false;bool hit=true;
 auto &cache=taskPoseCache().goal[8][0];for(int side=0;side<2;side++){double d=9;for(auto id:cache[side].use){V q=pts[id]-p.workCentre;if(fabsf(q.y)<=p.workHalf.y&&fabsf(q.dot(p.workForward))<=p.workHalf.z)d=std::min(d,(side?1.:-1.)*q.dot(p.workRight)-p.workHalf.x);}gaps[side]=d;hit&=fabs(d)<.004&&p.workAim[side]>.9999f;}
 if(hit){good++;worst=std::max({worst,fabs(gaps[0]),fabs(gaps[1])});}return hit;
}};
#include "flight-world.hpp"
#include "screen.hpp"
int main(int ac,char**av){
 assert(teef_human::load());int mode=ac>1?atoi(av[1]):0;bool video=ac>2,reverse=mode==6;
 ri::Floor floor=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl policy;policy.expected=floor;BalanceWalker walker(8,0,floor,policy,field);for(int i=0;i<48;i++)walker.step({{}},1./60.);
 SceneState w(walker.pose());reaction::Reaction rx;reaction::awareness::Scheduler scheduler(2);MeshWitness audit;
 std::unique_ptr<work011::Task>task;bool held=false,rewinding=false,committed=false,done=false,blocked=false;float gaze=0;
 int first=-1,final=-1,chooseTick=-1,revTick=-1,secureTick=-1,exitTick=-1,parkTick=-1,firstGrip=-1,frames=0,penetration=0,starts=0;
 double costAt0=-1,costAt1=-1,maxStep=0,travel=0,actualCost=0,minReserve=100;float maxPen=0;
 std::unique_ptr<Screen>scr;FILE*pipe=nullptr;std::vector<unsigned char>pixels;
 if(video){scr=std::make_unique<Screen>();pixels.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -preset fast -crf 23 -threads 3 -pix_fmt yuv420p -movflags +faststart native.mp4","w");assert(pipe);}
 std::ofstream events("events.txt");events<<std::fixed<<std::setprecision(5);
 std::ofstream log("trace.csv");log<<std::setprecision(9)<<"tick,choice,phase,rewind,focus,shock,known_control,known_route,observed_control_risk,observed_route_risk,effort_weight,control_cost,retreat_cost,control_eligible,retreat_eligible,token_state,token_x,token_y,token_z,bench,grip,gapL,gapR,control_gate,retreat_gate,root_x,root_z,yaw,step_count,reserve,checked_count,blocked,success,min_actor_z,min_actor_x,max_actor_x,actual_source1_age,actual_source2_age,source1_sample,source2_sample\n";
 for(int t=0;t<1600;t++){
  simulateToken(w,t);
  if(t==119){if(mode==1||mode==5)w.routeRisk=.55;if(mode==2)w.effortWeight=3.;if(mode==4){w.controlResource=false;w.routeAvailable=false;}if(mode==7)w.controlResource=false;}
  if(t==155&&mode==3)w.routeRisk=.40;
  if(t==260&&mode==5){w.routeAvailable=false;events<<t<<" ACTUAL alternate gate unavailable; new observable cue\n";}
  auto pre=walker.sample().state;auto pose=walker.pose();reaction::awareness::Agent observer{pose.root.x,pose.root.z};std::vector<reaction::awareness::Cue> cues;
  if(t==0)cues.push_back({0});if(w.token.dropTick==t||w.token.hitTick==t)cues.push_back({1});if(t==119){cues.push_back({1});cues.push_back({2});}if(t==155&&mode==3)cues.push_back({2});if(t==260&&mode==5)cues.push_back({2});if(secureTick==t-1&&secureTick>=0)cues.push_back({1});
  if(reverse)std::reverse(cues.begin(),cues.end());
  auto sampled=scheduler.advance(t,observer,cues,[&](int id)->std::vector<reaction::Packet>{
   // Explicitly scoped synthetic sensory channel; producer call only for admitted source.
   if(id==0)return {{0,reaction::Sound,.08,-1,1,false,true,0}};
   if(id==1){if(w.token.state==Queued||std::hypot(observer.x+.8,observer.z-.77)>7.)return {};bool live=!w.controlSet;double r=live?w.hazard:0;
    std::vector<reaction::Packet>q={{1,reaction::Sound,w.token.dropTick==t?.92:w.token.hitTick==t?.95:.12,-.8,.77,live,w.token.hitTick>=0,r},{1,reaction::Flash,w.controlResource?.86:.06,-.8,.77,live,w.token.hitTick>=0,r}};
    if(reverse)std::reverse(q.begin(),q.end());return q;}
   if(id==2){if(t<119||std::hypot(observer.x-1.03,observer.z-1.6)>7.)return {};std::vector<reaction::Packet>q={{2,reaction::Sound,.12,1.03,1.6,true,true,w.routeRisk},{2,reaction::Flash,w.routeAvailable?.84:.05,1.03,1.6,true,true,w.routeRisk}};
    if(reverse)std::reverse(q.begin(),q.end());return q;}
   return {};
  });
  for(int i:sampled.expired)rx.expire(i);auto rr=rx.step(t,sampled.packets,1./60.,true,scheduler.policy().freshTicks);
  auto c=scheduler.track(1),f=scheduler.track(2);bool ck=c.known,fk=f.known;
  bool ce=ck&&rx.lane(1,reaction::Flash).known&&rx.lane(1,reaction::Flash).last>.5&&!committed;
  bool fe=fk&&rx.lane(2,reaction::Flash).known&&rx.lane(2,reaction::Flash).last>.5;
  w.observedRisk0=ck?c.severity:-1.;w.observedRisk1=fk?f.severity:-1.;
  w.score0=ce?SceneState::cost(Engage,c.severity,w.effortWeight):-1;
  w.score1=fe?SceneState::cost(Retreat,f.severity,w.effortWeight):-1;
  auto choose=[&](){if(!ck||!fk||rr.shock>.34)return Undecided;if(!ce&&!fe)return NoAction;if(ce&&(!fe||w.score0<=w.score1))return Engage;return Retreat;};
  int recommended=choose();
  if(w.decision==Undecided&&recommended!=Undecided){
   w.decision=recommended;chooseTick=t;if(first<0){first=recommended;costAt0=w.score0;costAt1=w.score1;}
   final=recommended;events<<t<<" CHOOSE "<<actName(recommended)<<" observed costs "<<w.score0<<" "<<w.score1<<" risk "<<c.severity<<" "<<f.severity<<" effort weight "<<w.effortWeight<<" feasible "<<ce<<" "<<fe<<"\n";
   if(recommended==Engage){if(w.tokenReady&&w.controlResource){task=std::make_unique<work011::Task>(8,w.token.geom,pose);starts++;}else{w.decision=NoAction;blocked=true;events<<t<<" PHYSICAL control affordance unavailable\n";}}
   if(recommended==Retreat){committed=true;parkTick=t;}
   if(recommended==NoAction)blocked=true;
  }
  if(task&&w.decision==Engage&&!rewinding&&task->state().stage==Stage::Reach&&recommended==Retreat&&w.score1+.20<w.score0){
    rewinding=true;revTick=t;events<<t<<" RECONSIDER before latch: retreat cost "<<w.score1<<" beats engage "<<w.score0<<"\n";}
  int phase=-1;bool hit=false;
  if(task){
   walker.step({{}},1./60.);pose=walker.pose();
   auto stage=task->state().stage;
   if(rewinding){assert(task->retractReach(1./60.,pose));pose=task->pose();phase=int(task->state().stage);audit.read(pose,false);if(task->state().stage==Stage::Rest){task.reset();rewinding=false;w.decision=Retreat;final=Retreat;committed=true;parkTick=t;events<<t<<" WITHDRAWN, now retreat\n";}}
   else{
    Ev event=stage==Stage::Rest?Ev::Take:stage==Stage::Hold&&held?Ev::Place:Ev::Tick;
    bool allowed=!(stage==Stage::Secure&&task->state().elapsed>.415&&!held);
    if(allowed&&!task->step(event,1./60.,pose)){fprintf(stderr,"task rejected t%d stage%d\n",t,int(stage));return 4;}
    pose=task->pose();stage=task->state().stage;phase=int(stage);hit=audit.read(pose,true);
    auto&b=w.token;
    if(b.state==Deck&&task->state().latched[0]&&task->state().latched[1]&&hit&&held){b.state=Clamped;firstGrip=t;committed=true;events<<t<<" BOTH source hands contact verified\n";}
    if(b.state==Clamped){
      if(stage==Stage::Withdraw||stage==Stage::Done){assert((b.centre-b.geom.dest).length()<.004f);b.state=Caught;w.controlSet=true;secureTick=t;events<<t<<" CONTROL OBJECT seated and actual gate condition met\n";}
      else {assert(hit);V target=pose.workCentre+pose.workRight*float((audit.gaps[1]-audit.gaps[0])*.5);V delta=target-b.centre;assert(delta.length()<.028f);maxStep=std::max(maxStep,double(delta.length()));b.vel=delta/bayDt;b.centre=b.centre+b.vel*bayDt;}
    }
    held=hit;if(stage==Stage::Done){task.reset();parkTick=t;}
   }
  }else{
   // A motorized, support-bounded bench folds to a side bay for either
   // traversal; a flight choice does not resolve the unattended hazard.
   if(parkTick>=0&&w.bench>-1.82f){float old=w.bench;w.bench=std::max(-1.82f,w.bench-.030f);if(w.token.state!=Queued)w.token.centre.x+=w.bench-old;}
   if(w.controlSet)w.control.open=std::min(1.f,w.control.open+.024f);
   if(w.decision==Retreat){w.withdraw.open=std::clamp(w.withdraw.open+(w.routeAvailable?.020f:-.047f),0.f,1.f);}
   V target{};P cmd{};if(parkTick>=0&&w.bench<=-1.70f&&!done){
    Gate& G=w.decision==Engage?w.control:w.withdraw;bool perceivedOpen=w.decision==Engage?w.controlSet:fe;
    bool allowed=perceivedOpen&&G.open>=.99f;
    if(!perceivedOpen&&w.decision==Retreat){if(!blocked)events<<t<<" OBSERVED route denied after commitment, hold short of shutter\n";blocked=true;}
    target={G.x,0,G.z+(allowed?.65f:-.88f)};
    P v{target.x-pre.root.x,0,target.z-pre.root.z};double d=v.flat();if(d>.15)cmd=v*(std::min(.80,d*1.5)/d);
   }
   walker.step({cmd},1./60.);pose=walker.pose();auto ss=walker.sample().state;double dx=ss.root.x-pre.root.x,dz=ss.root.z-pre.root.z;travel+=hypot(dx,dz);
   if(!cmd.flat()&&rr.focus>=0){auto o=rx.observation(rr.focus);float yy=clamp(float(atan2(o.x-pose.root.x,o.z-pose.root.z)-ss.yaw),-.52f,.52f);gaze+=clamp(yy-gaze,-.026f,.026f);pose.headYaw+=gaze;pose.headPitch-=float(rr.shock)*.10f;}
   audit.read(pose,false);
   if(parkTick>=0&&w.bench<=-1.70f&&w.decision!=NoAction){
    Gate&G=w.decision==Engage?w.control:w.withdraw;
    bool allowed=G.open>=.99f&&(w.decision==Engage?w.controlSet:fe);
    float minz=1e9f,maxx=-1e9f,minx=1e9f;for(auto p:audit.pts){minz=std::min(minz,p.z);maxx=std::max(maxx,p.x);minx=std::min(minx,p.x);}
    if(allowed&&minz>G.z+.07f&&minx>G.x-G.half&&maxx<G.x+G.half&&!done){done=true;exitTick=t;events<<t<<" EXIT entire emitted mesh clears physically open route "<<actName(w.decision)<<"\n";}
   }
  }
  // Keep source skeleton and object proxy checks independent of visual effects.
  if(w.token.state!=Queued)if(inSolid(audit.pts,w.token.centre,w.token.geom.half,maxPen)){penetration++;if(penetration<4)fprintf(stderr,"token intersection t%d\n",t);}
  for(auto G:{w.control,w.withdraw}){
   if(inSolid(audit.pts,{G.x,1.22f+2.58f*G.open,G.z},{G.half,1.22f,.055f},maxPen)){penetration++;if(penetration<4)fprintf(stderr,"gate intersection t%d\n",t);}
   for(float sign:{-1.f,1.f})if(inSolid(audit.pts,{G.x+sign*(G.half+.08f),1.25f,G.z},{.07f,1.25f,.095f},maxPen)){penetration++;if(penetration<4)fprintf(stderr,"gate post overlap t%d\n",t);}
  }
  for(auto W:partitionWalls)if(inSolid(audit.pts,W.c,W.h,maxPen)){penetration++;if(penetration<4)fprintf(stderr,"partition overlap t%d\n",t);}
  if(inSolid(audit.pts,{-.8f,1.85f,.77f},{.17f,.32f,.13f},maxPen)){penetration++;if(penetration<4)fprintf(stderr,"beacon overlap t%d\n",t);}
  if(w.bench>-1.81f&&inSolid(audit.pts,{w.bench,w.token.geom.start.y-w.token.geom.half.y-.025f,w.token.geom.start.z},{.36f,.025f,.20f},maxPen)){penetration++;if(penetration<4)fprintf(stderr,"table top overlap t%d\n",t);}
  if(t>=36&&!done){double r=0.;if(w.controlSet)r=1.10+.60*(walker.sample().state.velocity.flat()>.12);
   else if(w.decision==Retreat)r=1.15+3.7*w.routeRisk+.60*(walker.sample().state.velocity.flat()>.12);
   else r=1.20+4*w.hazard+(task?1.20:0.);
   actualCost+=r/60.;w.reserve=std::max(0.,100.-actualCost);minReserve=std::min(minReserve,w.reserve);}
  auto ss=walker.sample().state;auto &b=w.token;
  float minActorZ=1e8f,minActorX=1e8f,maxActorX=-1e8f;for(auto p:audit.pts){minActorZ=std::min(minActorZ,p.z);minActorX=std::min(minActorX,p.x);maxActorX=std::max(maxActorX,p.x);}
  bool checked1=false,checked2=false;for(auto v:sampled.polls){if(v.source==1&&v.success)checked1=true;if(v.source==2&&v.success)checked2=true;}
  log<<t<<','<<w.decision<<','<<phase<<','<<rewinding<<','<<rr.focus<<','<<rr.shock<<','<<ck<<','<<fk<<','<<w.observedRisk0<<','<<w.observedRisk1<<','<<w.effortWeight<<','<<w.score0<<','<<w.score1<<','<<ce<<','<<fe<<','<<int(b.state)<<','<<b.centre.x<<','<<b.centre.y<<','<<b.centre.z<<','<<w.bench<<','<<hit<<','<<audit.gaps[0]<<','<<audit.gaps[1]<<','<<w.control.open<<','<<w.withdraw.open<<','<<ss.root.x<<','<<ss.root.z<<','<<ss.yaw<<','<<ss.steps<<','<<w.reserve<<','<<sampled.polls.size()<<','<<blocked<<','<<done<<','<<minActorZ<<','<<minActorX<<','<<maxActorX<<','<<(ck?t-c.lastObserved:-1)<<','<<(fk?t-f.lastObserved:-1)<<','<<checked1<<','<<checked2<<'\n';
  if(video&&t%3==0){scr->paint(pose,audit.head,w,t,phase,w.decision,pixels);assert(fwrite(pixels.data(),1,pixels.size(),pipe)==pixels.size());frames++;}
  if(done&&t>exitTick+30)break;if(w.reserve<=0&&!done){events<<t<<" SCORE budget depleted; no passage\n";break;}
 }
 if(pipe)assert(pclose(pipe)==0);
 printf("variant=%d first=%d final=%d choose_tick=%d reconsider_tick=%d grip=%d control_tick=%d exit_tick=%d success=%d blocked=%d cost_control=%.4f cost_retreat=%.4f actual_cost=%.5f remaining=%.5f travel=%.5f steps=%llu bilateral=%llu max_grip_gap=%.9f max_grasp_step=%.9f penetrations=%d max_pen=%.7f walker_rejects=%llu frames=%d rays=%llu texmat=%llu\n",mode,first,final,chooseTick,revTick,firstGrip,secureTick,exitTick,done,blocked,costAt0,costAt1,actualCost,w.reserve,travel,(unsigned long long)walker.sample().state.steps,(unsigned long long)audit.good,audit.worst,maxStep,penetration,maxPen,(unsigned long long)walker.rejected,frames,(unsigned long long)(scr?scr->rays:0),(unsigned long long)(scr?scr->samples:0));
 return walker.rejected||penetration?5:0;
}

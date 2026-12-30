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
#include "game.hpp"
#include "fixture-sensor.hpp"
#include "bay.hpp"
int main(int ac,char**av){
 assert(teef_human::load());int mode=ac>1?atoi(av[1]):0;bool video=ac>2;const bool contactEnabled=mode!=4,reverse=mode==5,schedule=getenv("RUGID_HAZARD_AWARENESS")!=nullptr;int mask=getenv("HAZ_OCCLUDE_SOURCE")?atoi(getenv("HAZ_OCCLUDE_SOURCE")):-1;reaction::awareness::Scheduler scheduler(2);
 ri::Floor floor=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl policy;policy.expected=floor;BalanceWalker walker(8,0,floor,policy,field);for(int i=0;i<48;i++)walker.step({{}},1./60.);
 const auto neutral=walker.pose();Piece a[3];for(int i=0;i<2;i++){a[i].geom=work011::fixture(neutral,8,i!=0);a[i].centre=a[i].geom.start;}
 a[2].geom=a[0].geom;a[2].geom.start={.22f,a[0].geom.start.y+.08f,a[0].geom.start.z+.015f};a[2].geom.dest=a[2].geom.start+V{.045f,0,0};a[2].geom.half={.090f,.075f,.092f};a[2].geom.lift=.025f;a[2].geom.retract=.003f;a[2].centre=a[2].geom.start+V{.40f,0,0};a[2].state=Deck;
 reaction::Reaction rx;MeshWitness w;BayGame g(mode);int active=-1,aborting=-1,aligning=0,firstStart=-1,firstKey=-1,firstParcel=-1,catches=0,frames=0,phase=-1,starts=0,missWindow=0;bool heldPrev=false,priorWindow=false,stagedParcel=false;double maxHandStep=0,maxPiecePen=0,maxIdleBodyPen=0;long long piecePenTicks=0,bodyPenTicks=0;float gaze=0,elevation=0;
 std::unique_ptr<work011::Task>task;std::unique_ptr<Screen>scr;std::vector<unsigned char>pix;FILE*pipe=nullptr;if(video){scr=std::make_unique<Screen>();pix.resize(1280*720*3);pipe=popen("ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -preset fast -crf 22 -threads 3 -pix_fmt yuv420p -movflags +faststart native.mp4","w");assert(pipe);}
 std::ofstream csv("trace-"+std::to_string(mode)+".csv");csv<<std::setprecision(8)<<"tick,focus,shock,emergency,active,phase,aborting,aligning,r0,r1,r2,r3,s0,s1,s2,s3,token,keydest,integrity,aux,window,gate,clear_streak,contact,gapL,gapR,p0s,p0x,p0y,p0z,p1s,p1x,p1y,p1z,ks,kx,ky,kz\n";
 std::unique_ptr<std::ofstream> awareness;if(schedule){awareness=std::make_unique<std::ofstream>("awareness.csv");*awareness<<std::setprecision(9)<<"tick,id,known,occluded,observed,age,lastAttempt,checks,successes,misses,event,rechecked,urgency,severity,magnitude,distance,confidence,cadence,focus,head_x,head_y,head_z\n";}
 std::ofstream ev("events-"+std::to_string(mode)+".txt");ev<<std::fixed<<std::setprecision(4);
 for(int t=0;t<1890;t++){
  walker.step({{}},1./60.);auto pose=walker.pose();std::vector<reaction::Packet> packets={{0,reaction::Sound,.12,-1,1,false,true,0}};
  if(mode==4&&active>=0&&task&&(task->state().stage==Stage::Secure&&task->state().elapsed>.415)){/* no grasp witness: the interaction remains pending */}
  for(int i=0;i<2;i++){auto &b=a[i];auto &s=b.geom;
   if(t==g.activated[i]){b.state=Air;b.centre=s.start+Y*(i?1.30f:1.75f);b.dropTick=t;ev<<t<<" FALL fragment "<<i<<"\n";}
   if(b.state==Air||b.state==Drop){V old=b.centre;b.vel=b.vel-Y*(9.81f*bayDt);b.centre=b.centre+b.vel*bayDt;float floorC=b.state==Air?s.start.y:.16f;if(b.state==Air)for(int j=0;j<3;j++)if(j!=i&&(a[j].state==Deck||a[j].state==Clamped)){V d=b.centre-a[j].centre;V h=b.geom.half+a[j].geom.half;if(fabsf(d.x)<h.x&&fabsf(d.z)<h.z)floorC=std::max(floorC,a[j].centre.y+h.y);}
    if(b.centre.y<=floorC){b.centre.y=floorC;if(b.state==Drop){b.state=Caught;b.catchTick=t;catches++;b.vel={};ev<<t<<" HOPPER fragment "<<i<<"\n";}else{if(b.taps==0)b.hitTick=t;b.taps++;b.vel.y=-b.vel.y*.16f;if(b.vel.y<.23f){b.state=Deck;b.vel={};}}}b.maxAir=std::max(b.maxAir,(old-b.centre).length());}
   if(b.state==Belt){b.vel=b.vel+s.forward*std::min(.55f-b.vel.dot(s.forward),1.7f*bayDt);b.centre=b.centre+b.vel*bayDt;b.slide=(b.centre-s.dest).dot(s.forward);if(b.slide>.60f)b.state=Drop;}
   if(!schedule&&b.state!=Queued){bool danger=b.state==Deck||b.state==Clamped||b.state==Air||obstructs(b);float motion=clamp(b.vel.length()*.2f+.03f);float sound=b.hitTick==t?.99f:(b.dropTick==t?.87f:.08f);for(int c=0;c<3;c++)packets.push_back({i+1,c,c==0?double(sound):c==1?double(danger?.32f:.02f):double(motion),b.centre.x,b.centre.z,danger,b.hitTick>=0,danger?g.severity[i]:0});}}
  g.update(t,a); if(mode!=1&&mode!=6&&t>=420&&t<595){g.severity[3]=.99;g.severity[2]=.62;}else if(mode!=6&&mode!=1){g.severity[3]=.51;g.severity[2]=.95;}
  if(!schedule)for(int k=2;k<4;k++)if(t>=g.activated[k]){bool live=g.isLive(k,t);double risk=live?g.severity[k]:0,flash=live?(t-g.activated[k]<25?.95:.42):.04;double x=k==2?.35:-.35,z=.24;
   for(int c=0;c<3;c++)packets.push_back({k+1,c,c==0?.15:c==1?flash:.04,x,z,live,t-g.activated[k]>20,risk});}
  if(!schedule&&g.window){packets.push_back({5,reaction::Flash,.36,-2.1,.30,false,true,0});}
  reaction::awareness::Result observed;
  if(schedule){FixtureSensor adapter{a,&g,t,mask};reaction::awareness::Agent observer{pose.root.x,pose.root.z};auto cues=adapter.cues(observer,priorWindow);if(reverse)std::reverse(cues.begin(),cues.end());
   observed=scheduler.advance(t,observer,cues,[&](int id){auto q=adapter.query(id,observer);if(reverse)std::reverse(q.begin(),q.end());return q;});
   for(auto id:observed.expired)rx.expire(id);packets=observed.packets;
  }
  if(reverse)std::reverse(packets.begin(),packets.end());auto resp=rx.step(t,packets,1./60.,schedule,scheduler.policy().freshTicks);
  if(priorWindow!=g.window){ev<<t<<" EXTERNAL lift window "<<g.window;if(!g.window&&g.gate<.99){missWindow++;ev<<" missed: field="<<g.field<<" clearStreak="<<g.clearStreak<<" catches="<<catches;}ev<<"\n";priorWindow=g.window;}
  std::array<float,4> values{};for(int i=0;i<4;i++)values[i]=g.value(i,t,rx.observation(i+1),i==active);
  int simultaneous=0,best=-1;float score=-1;for(int i=0;i<4;i++){if(g.isLive(i,t))simultaneous++;bool admissible=g.enabled(i,a,t);if(i<2&&a[i].state==Deck&&fabsf(a[i].centre.y-a[i].geom.start.y)>.001f)admissible=false;if(admissible&&values[i]>score){best=i;score=values[i];}}
  g.peak=std::max(g.peak,simultaneous);
  auto explain=[&](const char* kind,int why){ev<<t<<" "<<kind<<" "<<BayGame::label(why)<<" active="<<BayGame::label(active)<<" token="<<g.token<<" shock="<<resp.shock;for(int i=0;i<4;i++)ev<<" ["<<BayGame::label(i)<<":"<<values[i]<<","<<(g.isLive(i,t)?g.enabled(i,a,t)?"eligible":"blocked":"inactive")<<",due="<<g.limit[i]-t<<"]";ev<<"\n";};
  if(task&&aborting<0&&best>=0&&best!=active&&values[best]>values[active]+.18f&&task->state().stage==Stage::Reach){aborting=active;g.preempts++;explain("PREEMPT_BEFORE_GRIP",best);}
  int urgent=-1;for(int i=0;i<4;i++)if(g.isLive(i,t)&&(urgent<0||values[i]>values[urgent]))urgent=i;
  if(task&&urgent>=0&&urgent!=active&&values[urgent]>values[active]+.18f&&task->state().latched[0]){if(!g.retained)explain("DEFER_UNTIL_RELEASE",urgent);g.retained++;}
  if(!task&&!aligning&&best>=0&&resp.shock<.34f){active=best;int bi=active<2?active:2;
   if(active>=2){a[2].geom.dest=a[2].geom.start+V{active==2?.045f:-.045f,0,0};aligning=1;}
   else task=std::make_unique<work011::Task>(8,a[bi].geom,pose);
   starts++;if(firstStart<0)firstStart=active;heldPrev=false;explain("SELECT",active);}
  if(aligning==1){
   bool clear_for_key=true;
   if(a[0].state==Deck){stagedParcel=true;float& x=a[0].centre.x;x+=std::clamp(-.65f-x,-.018f,.018f);if(fabsf(x+.65f)>.0001f)clear_for_key=false;}
   for(int i=0;i<2;i++){if(a[i].state!=Queued&&a[i].state!=Deck&&a[i].state!=Caught){if(fabsf(a[i].centre.z-a[2].geom.start.z)<.23f)clear_for_key=false;}}
   if(clear_for_key){float& x=a[2].centre.x;x+=std::clamp(a[2].geom.start.x-x,-.014f,.014f);if(fabsf(a[2].centre.x-a[2].geom.start.x)<.0001f){task=std::make_unique<work011::Task>(8,a[2].geom,pose);aligning=0;explain("CASSETTE_ALIGNED",active);}}
  }
  if(aligning==2){float& x=a[2].centre.x;float dest=a[2].geom.start.x+.40f;x+=std::clamp(dest-x,-.014f,.014f);if(fabsf(x-dest)<.0001f){if(stagedParcel){float& px=a[0].centre.x;float pgoal=a[0].geom.start.x;px+=std::clamp(pgoal-px,-.018f,.018f);if(fabsf(px-pgoal)<.0001f)stagedParcel=false;}if(!stagedParcel){aligning=0;explain("CASSETTE_PARKED",g.keyDest);}}}
  bool hit=false;phase=-1;
  if(task){int bi=active<2?active:2;auto&b=a[bi];auto stage=task->state().stage;
   if(aborting>=0){assert(task->retractReach(1./60.,pose));pose=task->pose();stage=task->state().stage;phase=int(stage);w.read(pose,false);if(stage==Stage::Rest){explain("WITHDRAWN",active);task.reset();active=-1;aborting=-1;heldPrev=false;}}
   else{
    bool enabled=!(stage==Stage::Secure&&task->state().elapsed>.415&&!heldPrev)&&!(b.state==Clamped&&!heldPrev&&stage!=Stage::Release);
    if(enabled){Ev event=stage==Stage::Rest?Ev::Take:stage==Stage::Hold&&heldPrev?Ev::Place:Ev::Tick;if(!task->step(event,1./60.,pose)){fprintf(stderr,"Step reject tick=%d active=%d stage=%d elapsed=%.6f\n",t,active,int(stage),task->state().elapsed);return 3;}}
    pose=task->pose();stage=task->state().stage;phase=int(stage);hit=w.read(pose,true)&&contactEnabled;
    if(b.state==Deck&&task->state().latched[0]&&task->state().latched[1]&&hit&&heldPrev){b.state=Clamped;b.gripTick=t;if(bi==2&&firstKey<0)firstKey=t;if(bi<2&&firstParcel<0)firstParcel=t;ev<<t<<" GRIP "<<BayGame::label(active)<<"\n";}
    if(b.state==Clamped){if(stage==Stage::Withdraw||stage==Stage::Done){assert((b.centre-b.geom.dest).length()<.004f);b.releaseTick=t;b.vel={};if(bi==2){b.state=Caught;g.commit(active,t);explain("TOKEN_TRANSFERRED",active);}else{b.state=Belt;ev<<t<<" RELEASE_TO_BELT "<<active<<"\n";}}
      else{assert(hit);V target=pose.workCentre+pose.workRight*float((w.gaps[1]-w.gaps[0])*.5);V delta=target-b.centre;maxHandStep=std::max(maxHandStep,double(delta.length()));assert(delta.length()<.028f);b.vel=delta/bayDt;b.centre=b.centre+b.vel*bayDt;b.maxHold=std::max(b.maxHold,(b.centre-b.geom.start).length());}}
    heldPrev=hit;if(stage==Stage::Done){if(active>=2)aligning=2;task.reset();active=-1;heldPrev=false;}
   }
  }else{if(resp.focus>=0){auto o=rx.observation(resp.focus);float target=clamp(atan2f(o.x-pose.root.x,o.z-pose.root.z),-.50f,.50f);gaze+=clamp(target-gaze,-.025f,.025f);}float pitch=0;if(resp.focus==1||resp.focus==2){auto&b=a[resp.focus-1];pitch=clamp(-atan2f(b.centre.y-(pose.neck.y+.09f),std::max(.15f,(b.centre-pose.neck).span())),-.36f,.30f);}elevation+=clamp(pitch-elevation,-.024f,.024f);pose.headYaw+=gaze;pose.headPitch+=elevation-.12f*resp.shock;w.read(pose,false);}
  // Independent sampled collision witness for source-body and prop proxies.
  for(int i=0;i<3;i++)if(a[i].state!=Queued)for(int j=i+1;j<3;j++)if(a[j].state!=Queued){V d=a[i].centre-a[j].centre;V h=a[i].geom.half+a[j].geom.half;double pen=std::min({h.x-fabsf(d.x),h.y-fabsf(d.y),h.z-fabsf(d.z)});if(pen>1e-4){piecePenTicks++;maxPiecePen=std::max(maxPiecePen,pen);}}
  for(int i=0;i<3;i++)if(a[i].state==Deck||a[i].state==Clamped){double pen=0;V h=a[i].geom.half;for(V v:w.pts){V d=v-a[i].centre;pen=std::max(pen,double(std::min({h.x-fabsf(d.x),h.y-fabsf(d.y),h.z-fabsf(d.z)})));}if(pen>.004){bodyPenTicks++;if(pen>maxIdleBodyPen){maxIdleBodyPen=pen;fprintf(stderr,"source-body overlap %.5f tick%d piece%d state%d active%d stage%d align%d\n",pen,t,i,int(a[i].state),active,phase,aligning);}}}
  bool clear=!obstructs(a[0])&&!obstructs(a[1]);if(clear&&g.field)g.clearStreak++;else g.clearStreak=0;
  if(g.window&&(!schedule||(scheduler.track(5).known&&scheduler.track(5).magnitude>=.30))&&g.field&&g.integrity>25&&g.clearStreak>=45&&catches==2){if(g.gateStart<0){g.gateStart=t;explain("ACCEPT_EXTERNAL_LIFT",4);}g.gate=std::min(1.f,g.gate+bayDt*.95f);if(g.gate>=1&&g.finish<0)g.finish=t;}
  if(t%90==0)explain("REEVALUATE",best);
  if(schedule){for(int id=0;id<6;id++){auto&r=scheduler.track(id);if(!r.discovered)continue;bool event=false,polled=false;for(auto&p:observed.polls)if(p.source==id){event=p.event;polled=true;}
   *awareness<<t<<','<<id<<','<<r.known<<','<<r.occluded<<','<<r.lastObserved<<','<<(r.lastObserved<0?-1:t-r.lastObserved)<<','<<r.lastAttempt<<','<<r.attempts<<','<<r.success<<','<<r.misses<<','<<event<<','<<polled<<','<<scheduler.priority(id)<<','<<(r.known?r.severity:-1)<<','<<(r.known?r.magnitude:-1)<<','<<scheduler.proximity(id)<<','<<scheduler.freshness(id)<<','<<scheduler.cadence(id)<<','<<resp.focus<<','<<w.head.x<<','<<w.head.y<<','<<w.head.z<<'\n';
  }}
  csv<<t<<','<<resp.focus<<','<<resp.shock<<','<<resp.emergency<<','<<active<<','<<phase<<','<<aborting<<','<<aligning;for(int i=0;i<4;i++)csv<<','<<values[i];for(int i=0;i<4;i++)csv<<','<<(g.isLive(i,t)?g.enabled(i,a,t)?1:2:0);csv<<','<<g.token<<','<<g.keyDest<<','<<g.integrity<<','<<g.aux<<','<<g.window<<','<<g.gate<<','<<g.clearStreak<<','<<hit<<','<<w.gaps[0]<<','<<w.gaps[1];for(auto b:a)csv<<','<<int(b.state)<<','<<b.centre.x<<','<<b.centre.y<<','<<b.centre.z;csv<<'\n';
  if(video&&t%4==0&&(!getenv("CLIP_TICKS")||t<atoi(getenv("CLIP_TICKS")))){scr->paint(pose,w.head,a,t,phase,g.gate,pix,g,active,aborting);assert(fwrite(pix.data(),1,pix.size(),pipe)==pix.size());frames++;}
  if(g.finish>=0&&t>g.finish+45)break;
 }
 if(pipe)assert(pclose(pipe)==0);
 printf("variant=%d first=%d first_key=%d first_parcel=%d preempts=%d retainedTicks=%d peak=%d starts=%d caught=%d field=%d aux=%d token=%d integrity=%.2f gate_tick=%d finished=%d missing_windows=%d contact_ticks=%llu gap=%.9f step=%.9f rays=%llu texmat=%llu human=%llu frames=%d walker_rejects=%llu\n",mode,firstStart,firstKey,firstParcel,g.preempts,g.retained,g.peak,starts,catches,g.field,g.auxFilled,g.token,g.integrity,g.gateStart,g.finish,missWindow,(unsigned long long)w.good,w.worst,maxHandStep,(unsigned long long)(scr?scr->rays:0),(unsigned long long)(scr?scr->samples:0),(unsigned long long)(scr?scr->human:0),frames,(unsigned long long)walker.rejected);
 printf("sampled_prop_overlap_ticks=%lld max_prop_penetration_m=%.6f sampled_source_body_overlap_ticks=%lld max_source_penetration_m=%.6f\n",piecePenTicks,maxPiecePen,bodyPenTicks,maxIdleBodyPen);
 return walker.rejected?1:0;
}

#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "work-task.hpp"
#include "reaction.hpp"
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
#include "bay.hpp"
int main(int ac,char**av){
 assert(teef_human::load());int mode=ac>1?atoi(av[1]):0;const bool video=ac>2,mirror=mode==1,contactEnabled=mode!=2,rescueEnabled=mode!=3,reverse=mode==4;
 ri::Floor floor=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl policy;policy.expected=floor;BalanceWalker walker(8,0,floor,policy,field);for(int i=0;i<48;i++)walker.step({{}},1./60.);
 const auto neutral=walker.pose();Piece a[2];for(int i=0;i<2;i++){a[i].geom=work011::fixture(neutral,8,mirror^(i!=0));a[i].centre=a[i].geom.start;}
 reaction::Reaction rx;MeshWitness w;int active=-1;std::unique_ptr<work011::Task> task;bool heldPrev=false,clear=false,rescued=false;int safeStreak=0,unsafeTicks=0,pauses=0,gateTick=-1,finish=-1,catchCount=0,frames=0,first=-1;float gate=0,gaze=0,elevation=0,oldY=0;int phase=-1;uint64_t forced=0;float maxHandDelta=0;
 std::unique_ptr<Screen> scr;std::vector<unsigned char> pix;FILE*pipe=nullptr;if(video){scr=std::make_unique<Screen>();pix.resize(1280*720*3);pipe=popen("ffmpeg -hide_banner -loglevel error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -preset fast -crf 24 -threads 3 -pix_fmt yuv420p -movflags +faststart Reaction-Bay-02.mp4","w");assert(pipe);}
 std::ofstream log("trace-"+std::to_string(mode)+".csv");log<<std::setprecision(8)<<"tick,focus,shock,emergency,phase,stage0,x0,y0,z0,stage1,x1,y1,z1,contact,gapL,gapR,safe_streak,gate\n";
 for(int t=0;t<1280;t++){
  walker.step({{}},1./60.);auto pose=walker.pose();std::vector<reaction::Packet> packets={{0,reaction::Sound,.12,-1,1,false,true,0}};
  for(int i=0;i<2;i++){auto &b=a[i];auto &s=b.geom;
   if(t==(i?515:36)){b.state=Air;b.centre=s.start+Y*(i?1.30f:1.75f);b.dropTick=t;}
   if(b.state==Air||b.state==Drop){V old=b.centre;b.vel=b.vel-Y*(9.81f*bayDt);b.centre=b.centre+b.vel*bayDt;float floorC=b.state==Air?s.start.y:.16f; if(b.state==Air&&i&&a[0].state==Deck&&fabsf((b.centre-a[0].centre).dot(s.right))<2*s.half.x)floorC=std::max(floorC,a[0].centre.y+2*s.half.y);
    if(b.centre.y<=floorC){b.centre.y=floorC;if(b.state==Drop){b.state=Caught;b.catchTick=t;++catchCount;b.vel={};}else{if(b.taps==0)b.hitTick=t;b.taps++;b.vel.y=-b.vel.y*.16f;if(b.vel.y<.23f){b.state=Deck;b.vel={};}}}b.maxAir=std::max(b.maxAir,(old-b.centre).length());}
   if(b.state==Belt){b.vel=b.vel+s.forward*std::min(.55f-b.vel.dot(s.forward),1.7f*bayDt);b.centre=b.centre+b.vel*bayDt;b.slide=(b.centre-s.dest).dot(s.forward);if(b.slide>.60f)b.state=Drop;}
   if(b.state!=Queued){bool danger=obstructs(b);float motion=clamp(b.vel.length()*.2f+.03f);bool impact=(b.hitTick==t);float intensity=impact?.99f:(b.dropTick==t?.87f:.08f);for(int c=0;c<3;c++)packets.push_back({i+1,c,c==0?double(intensity):c==1?double(danger?.32f:.02f):double(motion),b.centre.x,b.centre.z,danger,b.hitTick>=0,danger?.84:0});}}
  if(mode==5)packets.resize(1);if(reverse)std::reverse(packets.begin(),packets.end());auto resp=rx.step(t,packets);
  int id=resp.emergency-1;if(active<0&&id>=0&&id<2&&a[id].state==Deck&&resp.shock<.34){active=id;auto st=a[id].geom;task=std::make_unique<work011::Task>(8,st,pose);heldPrev=false;}
  if(resp.shock>.44)pauses++;
  bool hit=false;phase=-1;
  if(task){auto&b=a[active];auto stage=task->state().stage;bool enabled=!(stage==Stage::Secure&&task->state().elapsed>.415&&!heldPrev)&&!(b.state==Clamped&&!heldPrev&&stage!=Stage::Release);
    if(enabled){Ev event=stage==Stage::Rest?Ev::Take:stage==Stage::Hold&&heldPrev?Ev::Place:Ev::Tick;assert(task->step(event,1./60.,pose));}
    pose=task->pose();stage=task->state().stage;phase=int(stage);hit=w.read(pose,true)&&contactEnabled;
    if(b.state==Deck&&task->state().latched[0]&&task->state().latched[1]&&hit&&heldPrev){b.state=Clamped;b.gripTick=t;if(first<0)first=t;}
    if(b.state==Clamped){if(stage==Stage::Withdraw||stage==Stage::Done){assert((b.centre-b.geom.dest).length()<.004f);b.state=Belt;b.releaseTick=t;b.vel={};}
      else{assert(hit);V handTarget=pose.workCentre+pose.workRight*float((w.gaps[1]-w.gaps[0])*.5);V delta=handTarget-b.centre;maxHandDelta=std::max(maxHandDelta,delta.length());assert(delta.length()<.028f);b.vel=delta/bayDt;b.centre=b.centre+b.vel*bayDt;b.maxHold=std::max(b.maxHold,(b.centre-b.geom.start).length());}}
    heldPrev=hit;if(stage==Stage::Done){task.reset();active=-1;heldPrev=false;}
  }else{if(resp.focus>=0){auto o=rx.observation(resp.focus);float target=clamp(atan2f(o.x-pose.root.x,o.z-pose.root.z),-.50f,.50f);gaze+=clamp(target-gaze,-.025f,.025f);}float targetPitch=0;if(resp.focus==1||resp.focus==2){auto &b=a[resp.focus-1];float dist=std::max(.15f,(b.centre-pose.neck).span());targetPitch=clamp(-atan2f(b.centre.y-(pose.neck.y+.09f),dist),-.36f,.30f);}elevation+=clamp(targetPitch-elevation,-.024f,.024f);pose.headYaw+=gaze;pose.headPitch+=elevation-.12f*resp.shock;w.read(pose,false);}
  clear=true;for(auto&b:a)if(obstructs(b))clear=false;if(clear)safeStreak++;else{safeStreak=0;unsafeTicks++;}
  if(t>=1110&&rescueEnabled&&safeStreak>=45&&catchCount==2){if(gateTick<0)gateTick=t;gate=std::min(1.f,gate+bayDt*.95f);if(gate>=1){rescued=true;if(finish<0)finish=t;}}
  log<<t<<','<<resp.focus<<','<<resp.shock<<','<<resp.emergency<<','<<phase;for(auto b:a)log<<','<<int(b.state)<<','<<b.centre.x<<','<<b.centre.y<<','<<b.centre.z;log<<','<<hit<<','<<w.gaps[0]<<','<<w.gaps[1]<<','<<safeStreak<<','<<gate<<'\n';
  if(video&&t%3==0&&(!getenv("PREVIEW")||t==48||t==222||t==453||t==1155)){scr->paint(pose,w.head,a,t,phase,gate,pix);assert(fwrite(pix.data(),1,pix.size(),pipe)==pix.size());frames++;}
  if(finish>=0&&t>finish+45)break;
 }
 if(pipe)assert(pclose(pipe)==0);for(int i=0;i<2;i++){auto b=a[i];printf("piece%d release_from_chute=%d impact=%d contacts=%d grip=%d release_to_belt=%d catch=%d clamp_travel=%.6f final=(%.5f,%.5f,%.5f)\n",i,b.dropTick,b.hitTick,b.taps,b.gripTick,b.releaseTick,b.catchTick,b.maxHold,b.centre.x,b.centre.y,b.centre.z);}
 printf("variant=%d captured=%d safe_streak=%d unsafe_ticks=%d opening=%d rescued=%d finish=%d bilateral_ticks=%llu max_gap=%.9f max_grasp_step=%.8f skin_vertices=%llu shocks=%d pauses=%d walker_rejects=%llu frames=%d rays=%llu texmat_pixels=%llu human_samples=%llu\n",mode,catchCount,safeStreak,unsafeTicks,gateTick,rescued,finish,(unsigned long long)w.good,w.worst,maxHandDelta,(unsigned long long)w.vertices,rx.starts,pauses,(unsigned long long)walker.rejected,frames,(unsigned long long)(scr?scr->rays:0),(unsigned long long)(scr?scr->samples:0),(unsigned long long)(scr?scr->human:0));
 bool expect=(mode!=2&&mode!=3&&mode!=5);return !(rescued==expect && (((mode==2||mode==5)&&catchCount==0&&first<0)||(mode!=2&&mode!=5&&catchCount==2&&w.good>150)) && !walker.rejected);
}

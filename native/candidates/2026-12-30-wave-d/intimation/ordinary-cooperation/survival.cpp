#define RUGID_WALK_QA 1
#include <render.hpp>
#include <human-render.hpp>
#include <profiles.hpp>
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iomanip>
#include <memory>
#include <limits>
#include <sstream>
void Frame::lensBand(int lo,int hi){for(int y=lo;y<hi;y++)for(int x=0;x<width;x++)image[y*width+x]=lensPixel(image[y*width+x],x,y);}
using ri::P;using teef_human::Quat;
// Fictional game-state contest. No physical attack, injury or medical model.
constexpr double tickDt=1./60.,lane=.92;constexpr int DUEL=0,RACE=1,COOP=2,CHOICE=3;
struct Case {int mode,variant;const char* label;double social[2],pace[2],reserve[2];bool inputB=true;};
static const Case cases[]={
 {DUEL,0,"DUEL / ABSTRACT RESOURCE CONTEST",{0,0},{.73,.73},{.45,.92}},
 {DUEL,1,"DUEL / REVERSED STARTING RESERVE",{0,0},{.73,.73},{.92,.45}},
 {RACE,0,"RACE / DIFFERENT PACE PREFERENCES",{0,0},{.78,.58},{1,1}},
 {RACE,1,"RACE / REVERSED PACE PREFERENCES",{0,0},{.58,.78},{1,1}},
 {COOP,0,"COOPERATE / BOTH SWITCHES REQUIRED",{1,1},{.70,.70},{1,1}},
 {COOP,1,"COOPERATE / SECOND SWITCH DISABLED",{1,1},{.70,.70},{1,1},false},
 {CHOICE,0,"CHOICE / SELF-ONLY POLICY",{0,0},{.72,.72},{1,1}},
 {CHOICE,1,"CHOICE / OTHER-WELFARE WEIGHTED POLICY",{1,1},{.72,.72},{1,1}},
 {CHOICE,2,"CHOICE / MIXED PREFERENCES",{1,0},{.72,.72},{1,1}}
};
struct SurvivalBody {
 std::unique_ptr<BalanceWalker> walker;
 unsigned who=0;double reserve=1,score=0;bool solo=false,arrived=false,survived=false,lost=false;
 P target;std::vector<V> vertices;
 uint64_t emitted=0;double maxRoot=0,slip=0,minGap=1e6,maxWrist=0;
 ri::State prior{};Quat previous[2][3]{};bool have=false;double maxJointTick=0;
};
struct EventLog {std::ofstream csv;EventLog():csv("survival-events.csv"){csv<<"case,tick,event,body,value0,value1,detail\n";csv<<std::setprecision(9);}
 void write(int c,int t,const char*type,int body,double a,double b,const char*detail){csv<<c<<','<<t<<','<<type<<','<<body<<','<<a<<','<<b<<','<<detail<<'\n';}
};
P command(P p,P target,double cap){P d=target-p;d.y=0;double len=d.flat();if(len<.13)return {};return d*(std::min(cap,std::max(.095,1.30*len))/len);}
double angleq(Quat a,Quat b){auto q=b.then({a.w,a.v*-1.f});return 2*atan2(double(q.v.length()),fabs(double(q.w)))*180./3.141592653589793;}
double gameUtility(double score,double reserve){return 2.0*score+1.3*reserve-(reserve<.17?10.:0.);}
int adjudicateSingle(bool a,bool b){return a&&b?-3:a?0:b?1:-1;}
bool near(P a,P b,double r=.19){return (a-b).flat()<=r;}
struct Result {bool complete=false,terminal=false;int winner=-1;int held=0,maxHeld=0;int steps[2]{};int arrivals[2]{-1,-1};int ticks=0,rounds=0;double minSeparation=10,maxRoot=0,slip=0,minGap=1e6,maxJoint=0;uint64_t vertices=0,rejected=0,overlap=0;};
struct Native {
 std::unique_ptr<Park> pk=std::make_unique<Park>();std::unique_ptr<Frame> f=std::make_unique<Frame>(*pk,Frame::DistrictProbeTag{});
 unsigned frames=0;uint64_t samples=0,rays=0,blocked=0;
 Native(){f->resolution(1);f->useLuminar=true;assert(f->enableHumanTexmat(true));}
 void drawCase(const Case& c,const SurvivalBody (&b)[2],const Result&r,std::vector<unsigned char>&rgb){
  f->tris.clear();for(auto&bin:f->bins)bin.clear();f->image.assign(f->width*f->height,pack({47,64,71}));f->depth.assign(f->image.size(),0);f->texmatShaded.fill(0);for(auto&x:f->humanSamples)x.fill(0);for(auto&x:f->humanLayerReads)x.fill(0);
  V focus{0,.78f,2.05f};f->eye=focus+V{3.7f,3.3f,-3.2f};f->forward=(focus-f->eye).normal();f->right=f->forward.side().normal();f->up=cross(f->right,f->forward).normal();f->focus=910;f->cy=359;f->brixtonMode=false;f->useCharacterShadows=false;f->fogRamp=0;f->wet=0;f->t=12;f->regionalLights={{focus+V{2,3,1},7}};
  f->meshCollect=true;f->meshReceive=true;f->meshReceiverTex=Frame::DIESEL_FIRST;f->meshLight.begin();
  for(int i=-6;i<6;i++)for(int j=-4;j<15;j++){float x=i*.4f,z=j*.4f;V col=(i+j)&1?V{81,93,96}:V{89,100,102};f->face({x,0,z},{x+.4f,0,z},{x+.4f,0,z+.4f},{x,0,z+.4f},col,Frame::DIESEL_FIRST);}
  for(int k=0;k<2;k++){
   P t=b[k].target;V cl=b[k].arrived?V{75,197,125}:V{59,123,170};if(c.mode==CHOICE&&b[k].solo)cl=b[k].arrived?V{204,166,65}:V{150,100,52};
   f->box({float(t.x),-.009f,float(t.z)},{.41f,0,0},Y*.010f,{0,0,.43f},cl);
  }
  // This geometric marker is a game-state objective, not a physical trap.
  if(c.mode==RACE) f->box({0,.001f,3.65f},{1.65f,0,0},Y*.01f,{0,0,.035f},{93,193,143});
  if(c.mode==COOP||c.mode==CHOICE)f->box({0,.22f,4.25f},{.25f,0,0},Y*.22f,{0,0,.10f},r.complete?V{83,205,136}:V{185,137,65});
  teef_human::contactAuditOnly=false;for(int k=0;k<2;k++)teef_human::draw(*f,b[k].walker->pose(),b[k].who,true);
  f->meshCollect=false;assert(f->meshLight.build());assert(f->meshLight.bake({1.7f,4.1f,1},7.f,-3,-2,7.f,0.f,[](int tex,float u,float v){return !teef_human::surface(tex)||(teef_human::sample(tex,u,v)>>24)>=102;}));rays+=f->meshLight.stats.rays;blocked+=f->meshLight.stats.blocked;f->raster();for(auto&x:f->humanSamples)for(auto n:x)samples+=n;
  for(size_t i=0;i<f->image.size();i++){auto p=f->image[i];rgb[3*i]=p;rgb[3*i+1]=p>>8;rgb[3*i+2]=p>>16;}
  frames++;
 }
};
// Paired support geometry and source mesh audit. Disjoint AABBs, not general CCD.
bool audit(Native& n,SurvivalBody& b,Result&r){
 using namespace teef_human;
 auto p=b.walker->pose();auto state=b.walker->sample().state;
 n.f->eye=p.root+V{0,1,2};contactAuditOnly=true;b.vertices.clear();taskSurfaceAudit=&b.vertices;draw(*n.f,p,b.who,true);taskSurfaceAudit=nullptr;contactAuditOnly=false;
 if(!groundAudit.valid||b.vertices.size()!=population[b.who].lod[0].v.size())return false;
 b.emitted+=b.vertices.size();r.vertices+=b.vertices.size();auto&S=population[b.who].seg;
 for(int k=0;k<2;k++){int j=S[1].a.x<0?1+21*k:22-21*k;
  for(int i=0;i<3;i++){auto q=turnActualLinks[j+i].q;if(b.have)b.maxJointTick=std::max(b.maxJointTick,angleq(b.previous[k][i],q));b.previous[k][i]=q;}
  if(b.have&&b.prior.feet[k].planted&&state.feet[k].planted)b.slip=std::max(b.slip,(state.feet[k].p-b.prior.feet[k].p).len());
 }
 if(b.have)b.maxRoot=std::max(b.maxRoot,(state.root-b.prior.root).len());
 b.prior=state;b.have=true;
 b.minGap=std::min(b.minGap,std::min(groundAudit.minGap[0],groundAudit.minGap[1]));
 bool contact=near(state.root,b.target)&&state.velocity.flat()<.095;
 bool shoeInside=false;
 for(int k=0;k<2;k++)if(state.feet[k].planted)for(auto v:emittedShoe[k]){
  if(fabs(v.x-b.target.x)<=.40&&fabs(v.z-b.target.z)<=.42&&fabs(v.y)<.005)shoeInside=true;
 }
 b.arrived=contact&&shoeInside;
 return true;
}
void spacing(SurvivalBody(&b)[2],Result&r){
 double minx[2]{1e9,1e9},maxx[2]{-1e9,-1e9},minz[2]{1e9,1e9},maxz[2]{-1e9,-1e9};
 for(int k=0;k<2;k++)for(auto v:b[k].vertices){minx[k]=std::min(minx[k],double(v.x));maxx[k]=std::max(maxx[k],double(v.x));minz[k]=std::min(minz[k],double(v.z));maxz[k]=std::max(maxz[k],double(v.z));}
 double x=std::max({0.,minx[0]-maxx[1],minx[1]-maxx[0]}),z=std::max({0.,minz[0]-maxz[1],minz[1]-maxz[0]});r.minSeparation=std::min(r.minSeparation,hypot(x,z));if(x==0&&z==0)r.overlap++;
}
Result runCase(int id,const Case& c,Native&native,EventLog&log,FILE*pipe,std::vector<unsigned char>&rgb,std::ofstream& cues){
 ri::Floor floor=[](double,double){return 0.;};std::function<float(V)> field=[](V){return 0.f;};ri::GroundControl policy;policy.expected=floor;
 SurvivalBody b[2];Result r;
 for(int k=0;k<2;k++){double x=k?lane:-lane;b[k].who=k?3:8;b[k].reserve=c.reserve[k];b[k].walker=std::make_unique<BalanceWalker>(b[k].who,k,floor,policy,field,0,true,ri::P{x,0,0});
  if(c.mode==CHOICE){
   // Same fictional survival reward; shortcut is easier in level-design time,
   // but a weighted social cost accounts for the other attempted survival.
   double soloCost=2.10/c.pace[k],coopCost=4.0/c.pace[k]+1.5;
   double us=100-soloCost-20*c.social[k],uc=100-coopCost+3*c.social[k];b[k].solo=us>uc;
   log.write(id,0,"UTILITY",k,us,uc,b[k].solo?"SOLO":"COOP");
   b[k].target={x,0,b[k].solo?2.10:4.0};
  }else b[k].target={x,0,c.mode==DUEL?2.4:c.mode==RACE?3.65:4.0};
  log.write(id,0,"GOAL",k,b[k].target.x,b[k].target.z,"WORLD_CONTACT");
 }
 int end=-1,nextRound=-1;
 unsigned begin=native.frames;
 for(int t=0;t<1400;t++){
  bool finished=r.complete||r.terminal;
  for(int k=0;k<2;k++){auto root=b[k].walker->sample().state.root;auto desire=finished?P{}:command(root,b[k].target,c.pace[k]);
   b[k].walker->step({desire},tickDt);if(!audit(native,b[k],r))throw std::runtime_error("native body pose not admitted");}
  spacing(b,r);
  for(int k=0;k<2;k++)if(b[k].arrived&&r.arrivals[k]<0){r.arrivals[k]=t;log.write(id,t,"CONTACT",k,b[k].walker->sample().state.root.x,b[k].walker->sample().state.root.z,"SOURCE_SHOE_ON_PLATE");}
  if(!finished){
   if(c.mode==DUEL&&b[0].arrived&&b[1].arrived){
    if(nextRound<0)nextRound=t;
    if(t>=nextRound){nextRound=t+30;r.rounds++;double ns[2]{},nr[2]{};bool choose[2]{};
     for(int k=0;k<2;k++){auto &a=b[k];double spend=.22;double commit=gameUtility(a.score+1,a.reserve-spend);double recover=gameUtility(a.score,std::min(1.,a.reserve+.24));
      choose[k]=a.reserve>=spend&&commit>recover;ns[k]=a.score+(choose[k]?1:0);nr[k]=choose[k]?a.reserve-spend:std::min(1.,a.reserve+.24);
      log.write(id,t,"CONTEST_UTILITY",k,commit,recover,choose[k]?"COMMIT_GAME_POINT":"RECOVER_GAME_RESERVE");
     }
     for(int k=0;k<2;k++){b[k].score=ns[k];b[k].reserve=nr[k];log.write(id,t,"CONTEST_STATE",k,b[k].score,b[k].reserve,"ABSTRACT_POINTS_AND_RESERVE");}
     // Simultaneous qualification is shared, avoiding arbitrary hardcoded winner tie-break.
     if(ns[0]>=4||ns[1]>=4){r.complete=true;r.winner=adjudicateSingle(ns[0]>=4,ns[1]>=4);if(r.winner==-3)b[0].lost=b[1].lost=true;else{b[r.winner].survived=true;b[1-r.winner].lost=true;}log.write(id,t,"RESOLVED",r.winner,ns[0],ns[1],"ABSTRACT_CONTEST");}
    }
   }else if(c.mode==RACE&&(b[0].arrived||b[1].arrived)){
    r.complete=true;r.winner=adjudicateSingle(b[0].arrived,b[1].arrived);if(r.winner==-3)b[0].lost=b[1].lost=true;else{b[r.winner].survived=true;b[1-r.winner].lost=true;}log.write(id,t,"RESOLVED",r.winner,b[0].walker->sample().state.root.z,b[1].walker->sample().state.root.z,"RACE_CONTACT");
   }else if(c.mode==COOP||c.mode==CHOICE){
    bool s0=b[0].arrived&&(c.mode==CHOICE&&b[0].solo),s1=b[1].arrived&&(c.mode==CHOICE&&b[1].solo);
    if(s0||s1){r.terminal=true;r.winner=adjudicateSingle(s0,s1);if(r.winner==-3)b[0].lost=b[1].lost=true;else{b[r.winner].survived=true;b[1-r.winner].lost=true;}log.write(id,t,"SOLO_RESOLVED",r.winner,0,0,"OTHER_ATTEMPT_LOST_GAME_EVENT");}
    else{
     bool activate=b[0].arrived&&b[1].arrived&&c.inputB&&!b[0].solo&&!b[1].solo;
     r.held=activate?r.held+1:0;r.maxHeld=std::max(r.maxHeld,r.held);
     if(r.held>=90){r.complete=true;r.winner=-2;b[0].survived=b[1].survived=true;log.write(id,t,"COOP_RESOLVED",-2,90,0,"BOTH_CONTACTS_HELD_1_5_SECONDS");}
    }
   }
  }
  if((r.complete||r.terminal)&&end<0)end=t;
  if(pipe&&t%5==0){native.drawCase(c,b,r,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());}
  if(end>=0&&t>end+65){r.ticks=t+1;break;}
  if(c.mode==COOP&&!c.inputB&&t>620){r.ticks=t+1;break;}
  r.ticks=t+1;
 }
 for(int k=0;k<2;k++){r.maxRoot=std::max(r.maxRoot,b[k].maxRoot);r.slip=std::max(r.slip,b[k].slip);r.minGap=std::min(r.minGap,b[k].minGap);r.maxJoint=std::max(r.maxJoint,b[k].maxJointTick);r.rejected+=b[k].walker->rejected;r.steps[k]=b[k].walker->sample().state.steps;}
 if(pipe)cues<<id<<','<<begin<<','<<native.frames<<','<<r.winner<<','<<r.complete<<','<<r.terminal<<'\n';
 log.write(id,r.ticks,"END",r.winner,b[0].survived,b[1].survived,r.complete||r.terminal?"RESOLVED":"HELD");
 printf("case=%d mode=%d variant=%d complete=%d terminal=%d winner=%d ticks=%d arrivals=%d/%d rounds=%d held=%d steps=%d/%d vertices=%llu min_separation=%.9f overlap=%llu rejected=%llu planted_drift=%.9f sole_gap=%.9f max_root_tick=%.9f arm_tick_max=%.6f survival=%d/%d\n",id,c.mode,c.variant,r.complete,r.terminal,r.winner,r.ticks,r.arrivals[0],r.arrivals[1],r.rounds,r.maxHeld,r.steps[0],r.steps[1],(unsigned long long)r.vertices,r.minSeparation,(unsigned long long)r.overlap,(unsigned long long)r.rejected,r.slip,r.minGap,r.maxRoot,r.maxJoint,b[0].survived,b[1].survived);
 assert(!r.overlap&&!r.rejected&&r.slip<1e-7&&r.minGap>-.00001&&r.maxRoot<.02);
 return r;
}
int main(int argc,char**argv){
 assert(adjudicateSingle(true,true)==-3&&adjudicateSingle(false,false)==-1&&adjudicateSingle(true,false)==0&&adjudicateSingle(false,true)==1);assert(teef_human::load());bool media=argc>1;Native n;EventLog log;std::ofstream cues("video-cues.csv");cues<<"case,begin_frame,end_frame,winner,complete,terminal\n";FILE*pipe=nullptr;std::vector<unsigned char>rgb;
 if(media){rgb.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -preset fast -crf 31 -threads 2 -pix_fmt yuv420p -movflags +faststart raw-survival.mp4","w");assert(pipe);}
 Result r[9];
 for(int i=0;i<9;i++){// Render one each, plus both counterfactual choice cases. Full QA still runs all nine.
  FILE*p=media&&(i==0||i==2||i==4||i==6||i==7)?pipe:nullptr;r[i]=runCase(i,cases[i],n,log,p,rgb,cues);
 }
 assert(r[0].complete&&r[1].complete&&r[0].winner==1&&r[1].winner==0);
 assert(r[2].complete&&r[3].complete&&r[2].winner==0&&r[3].winner==1);
 assert(r[4].complete&&r[4].winner==-2&&r[4].maxHeld==90);
 assert(!r[5].complete&&!r[5].terminal&&r[5].maxHeld==0&&r[5].arrivals[1]>=0);
 assert(r[6].terminal&&!r[6].complete&&r[7].complete&&r[7].winner==-2&&r[8].terminal&&r[8].winner==1);
 if(pipe)assert(pclose(pipe)==0);printf("native_frames=%u texmat_samples=%llu luminar_rays=%llu blocked_rays=%llu verified_all=1\n",n.frames,(unsigned long long)n.samples,(unsigned long long)n.rays,(unsigned long long)n.blocked);
}

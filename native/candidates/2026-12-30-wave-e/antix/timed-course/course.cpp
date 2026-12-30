#define main prior_antix_main
#include "prior.cpp"
#undef main
#include "cadence.hpp"
#include "scheduler.hpp"
#include <array>
// Timed, non-weapon arcade controls. A moving cursor on a digital clock enters
// a coloured band. An accepted hand-controller dwell clears a virtual token;
// no aim, physical targeting, projectiles, weapon, opponent or combat model.
struct ClockGame {
 static constexpr int N=4;
 static constexpr double releases[N]={.55,1.95,3.45,4.9};
 static constexpr int periods[N]={85,97,89,103};
 static constexpr int offsets[N]={11,31,61,19};
 int tick=0,cleared=0,attempts=0,miss=0,denied=0,active=0,released=0,forced=0;
 int phase(int i,int t)const{return (t+offsets[i])%periods[i];}
 bool window(int i,int t)const{return phase(i,t)<40;}
 void observe(double z){while(released<N&&z>=releases[released])released++;}
 bool begin(){if(active||cleared>=released)return false;active=++attempts;return true;}
 int step(bool ready,bool force){int result=0;
  if(active&&ready){if(force){denied++;result=3;}else if(window(cleared,tick)){cleared++;result=1;}else{miss++;result=2;}active=0;}
  tick++; return result;
 }
};
struct Run{
 World world;BalanceWalker w;Route route;ClockGame g;bool finished=false;int bad=0;double minRoot=100;
 Run(World src,const BalanceWalker&actor):world(src),w(actor),route(world,w.sample().state.root,1){}
 int step(const World*&query,bool sequential,bool force){
  QueryScope scope(query,&world);
  auto root=w.sample().state.root;auto desired=route.command(world,root);
  if(!route.possible){bad++;return -1;}
  if(sequential&&g.active)desired=P{};
  MultiRequest r;r.enabled=true;r.epoch=g.attempts+1;r.inspectSide=0;r.gesture=g.active!=0;r.arm[1]=g.active?.95:0.;r.curl[1]=g.active?.78:.18;r.arm[0]=0;r.curl[0]=.18;
  auto p=w.pose();auto md=rv(desired);if(md.length()<.1f)md=p.forward;r.gazeKnown=true;r.gazeWorld=p.neck+Y*.13f+md.normal()*1.8f;
  auto rejected=w.rejected;w.step({desired},stepDt,SenseAvailability{},r);if(w.rejected!=rejected){bad++;return -1;}
  bool ready=g.active&&w.multiState().gestureTicks>=30;
  int result=g.step(ready,force);auto s=w.sample().state;
  g.observe(s.root.z);
  for(auto b:world.objects)minRoot=std::min(minRoot,world.distance(s.root,b));
  if(minRoot<.60){bad++;return -1;}
  finished=route.stage==1&&(s.root-finish).flat()<.15&&g.cleared==ClockGame::N;
  return result;
 }
};
struct Pred{int offset=-1,result=0,work=0;uint64_t hash=0;};
Pred predict(Run r,const World*&query,bool sequential,int wait,bool denied){
 Pred p;
 for(int j=0;j<90;j++){
  if(j==wait&&!r.g.begin())return p;
  int res=r.step(query,sequential,denied);++p.work;
  if(res<0)return p;
  if(res){p.offset=j;p.result=res;p.hash=fingerprint(0,r.w);return p;}
 }
 return p;
}
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):0;unsigned who=argc>2?atoi(argv[2]):8;bool media=argc>3;assert(mode>=0&&mode<=3&&who<10);assert(teef_human::load());
 World scene(2);const World*query=&scene;ri::Floor floor=[&](double x,double z){return query->floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};ri::GroundControl policy;policy.expected=floor;BalanceWalker live(who,who%2,floor,policy,field);
 Run r(scene,live);query=&r.world;bool sequential=mode==1,reactive=mode==2,denial=mode==3;
 antix::Cadence cadence;uint64_t rev=1;int frames=0,moveActive=0,activeTicks=0,reviews=0,predWork=0,matched=0,scheduled=-1;double maxSpeed=0,minGap=1e3,highest=0;
 uint64_t verts=0;Pred chosen,fail;int started=-1;
 std::ofstream trace("trace.csv"),events("events.csv");trace<<std::setprecision(17)<<"tick,x,y,z,speed,released,cleared,attempts,miss,deny,active,gesture,result,forecast_hash,actual_hash,mesh_gap,foot_support\n";
 events<<"review_tick,target,start_tick,offset,accept_result,accept_hash,fail_result,fail_hash,work\n";
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});std::unique_ptr<Screen>screen;FILE*pipe=nullptr;std::vector<unsigned char>rgb;
 if(media){screen=std::make_unique<Screen>();rgb.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawtext=text='ANTIX / TIMED ARCADE CIRCUIT':fontcolor=white:fontsize=25:x=22:y=15,drawtext=text='Four timed virtual controls  |  Moving cursor + green acceptance band':fontcolor=white:fontsize=17:x=22:y=47,drawtext=text='TOKENS CLEARED':fontcolor=white:fontsize=14:x=22:y=79,drawtext=text='ACTIVE CONTROL':fontcolor=white:fontsize=14:x=22:y=123\" -an -c:v libx264 -preset fast -crf 26 -threads 2 -pix_fmt yuv420p -movflags +faststart capture.mp4","w");assert(pipe);}
 for(int t=0;t<2400;t++){
  const auto&pre=r.w.sample().state;bool pending=r.g.cleared<r.g.released;
  auto p=cadence.update(t,{rev,pending?.85:.15,0.,0.,pending?.8:.15,pre.swing>=0&&pre.phase>=.5&&pre.phase<.9});
  if(pending&&!r.g.active){
   if(reactive){if(r.g.window(r.g.cleared,t)){r.g.begin();started=t;}}
   else{
    if(scheduled<0&&p.kind!=antix::Review::None){
     auto before=fingerprint(0,r.w);int prior=r.g.tick;int work=0;
     // Search candidate start times in the bounded horizon, using actual
     // native state forks and ordinary timed-control rules. Plan both outcomes.
     // Clock phases are public arcade oscillator observations.
     for(int wait=0;wait<=59;wait++){
      Pred ok=predict(r,query,sequential,wait,false);work+=ok.work;
      if(ok.result==1){chosen=ok;fail=predict(r,query,sequential,wait,true);work+=fail.work;assert(fail.result==3&&fail.offset==ok.offset&&fail.hash==ok.hash);scheduled=t+wait;
       events<<t<<','<<r.g.cleared<<','<<scheduled<<','<<ok.offset<<','<<ok.result<<','<<ok.hash<<','<<fail.result<<','<<fail.hash<<','<<work<<'\n';break;}
     }
     predWork+=work;reviews++;assert(before==fingerprint(0,r.w)&&prior==r.g.tick&&query==&r.world);
    }
    if(scheduled==t){assert(r.g.begin());started=t;scheduled=-1;}
   }
  }
  bool active=r.g.active!=0;int oldReleased=r.g.released;int result=r.step(query,sequential,denial&&r.g.attempts==1);
  if(result<0)break;if(oldReleased!=r.g.released)rev++;
  uint64_t hash=fingerprint(0,r.w),forecastHash=0;
  if(result){rev++;if(!reactive){forecastHash=result==3?fail.hash:chosen.hash;assert(hash==forecastHash&&result==(result==3?fail.result:chosen.result));matched++;}}
  auto s=r.w.sample().state;auto pose=r.w.pose();auto m=r.w.multiState();maxSpeed=std::max(maxSpeed,s.velocity.flat());highest=std::max(highest,r.world.terrain(s.root.x,s.root.z));if(active){activeTicks++;if(s.velocity.flat()>.20)moveActive++;}
  fr->eye=pose.root+V{0,1,2};std::vector<V>pts;teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*fr,pose,who,true);teef_human::taskSurfaceAudit=nullptr;assert(teef_human::groundAudit.valid);verts+=pts.size();
  double gap=1e3;for(auto b:r.world.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}gap=std::min(gap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}minGap=std::min(minGap,gap);
  trace<<t<<','<<s.root.x<<','<<s.root.y<<','<<s.root.z<<','<<s.velocity.flat()<<','<<r.g.released<<','<<r.g.cleared<<','<<r.g.attempts<<','<<r.g.miss<<','<<r.g.denied<<','<<r.g.active<<','<<m.gestureTicks<<','<<result<<','<<forecastHash<<','<<hash<<','<<gap<<','<<teef_human::groundAudit.valid<<'\n';
  if(media&&(t==0||t*24/60!=(t-1)*24/60)){teef_human::contactAuditOnly=false;screen->uiTick=r.g.tick;screen->uiCleared=r.g.cleared;screen->uiReleased=r.g.released;screen->render(r.world,r.route.plan,pose,who,finish,rgb);
   auto rect=[&](int X,int Y0,int W,int H,int R,int G,int B){for(int y=Y0;y<Y0+H;y++)for(int x=X;x<X+W;x++){size_t j=3*(y*1280+x);rgb[j]=R;rgb[j+1]=G;rgb[j+2]=B;}};
   rect(0,0,1280,74,16,32,41);
   for(int k=0;k<4;k++){rect(22+k*51,99,42,15,k<r.g.cleared?70:35,k<r.g.cleared?205:k<r.g.released?135:58,k<r.g.cleared?151:75);}
   int i=std::min(r.g.cleared,3),period=ClockGame::periods[i];rect(22,146,350,14,30,42,55);rect(22,146,350*40/period,14,55,163,105);
   int pos=22+348*r.g.phase(i,r.g.tick)/period;rect(pos,142,3,23,245,242,205);
   if(active)rect(22,168,std::min(350,int(350*m.gestureTicks/30)),9,77,180,240);
   assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());frames++;}
  if(r.finished)break;
 }
 if(pipe)assert(pclose(pipe)==0);
 std::cout<<"mode="<<mode<<" complete="<<r.finished<<" ticks="<<r.g.tick<<" tokens="<<r.g.cleared<<" attempts="<<r.g.attempts<<" miss="<<r.g.miss<<" denied="<<r.g.denied<<" moving_active="<<moveActive<<" active_ticks="<<activeTicks<<" forecasts="<<reviews<<" speculative="<<predWork<<" exact_outcomes="<<matched<<" native_rejected="<<r.bad<<" mesh_vertices="<<verts<<" min_gap="<<minGap<<" max_speed="<<maxSpeed<<" max_terrain="<<highest<<" frames="<<frames<<" texmat="<<(screen?screen->samples:0)<<" rays="<<(screen?screen->rays:0)<<"\n";
 return r.finished&&minGap>0&&r.bad==0?0:3;
}

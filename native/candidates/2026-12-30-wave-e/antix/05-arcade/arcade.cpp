#define main prior_multitask_main
#include "prior.cpp"
#undef main
#include "cadence.hpp"
#include "arena.hpp"
#include <iomanip>
struct Run{
 World world;BalanceWalker w;Route route;Arena a;bool finished=false;int bad=0;double minGap=1e3;
 Run(World src,const BalanceWalker&actor,int lane=1):world(src),w(actor),route(world,w.sample().state.root,lane){}
 bool step(const World*&query,bool sequential){
  QueryScope scope(query,&world);
  auto root=w.sample().state.root;P desired=finished?P{}:route.command(world,root);
  if(!route.possible){bad++;return true;}
  bool active=a.active!=0;
  if(sequential&&active)desired=P{};
  MultiRequest r;r.enabled=true;r.epoch=a.serial+1;r.inspectSide=0;r.gesture=active;r.arm[1]=active?.95:0.;r.curl[1]=active?.78:.18;r.arm[0]=0;r.curl[0]=.18;
  auto p=w.pose();auto md=rv(desired);if(md.length()<.1f)md=p.forward;r.gazeKnown=true;r.gazeWorld=p.neck+Y*.13f+md.normal()*1.8f;
  uint64_t before=w.rejected;w.step({desired},stepDt,SenseAvailability{},r);
  if(w.rejected!=before){bad++;return true;}
  // A game signal is acknowledged only after actual accepted hand-actuator dwell.
  // No targeting, ballistic effects, firearm controls or spatial attack mechanics.
  bool ready=active&&w.multiState().gestureTicks>=30;
  a.tickScore(ready);auto s=w.sample().state;
  for(auto b:world.objects)minGap=std::min(minGap,world.distance(s.root,b));
  if(minGap<.60){bad++;return true;}
  finished=route.stage==1&&(s.root-finish).flat()<.15;
  return finished||a.lost;
 }
};
struct Result{bool win=false,lost=false;int peak=0,score=0,used=0,steps=0,accepted=0,rejected=0;double progress=0;int ackOffset=-1,ackScore=-1;uint64_t ackHash=0;};
Result predict(Run&live,const World*&query,bool start,bool rejectFirst,bool sequential,int horizon){
 Run fork=live;fork.a.peak=fork.a.pressure;int prior=fork.a.spent;
 if(start)fork.a.begin();fork.a.deniedSerial=rejectFirst?fork.a.active:0;int n=0,ackOffset=-1,ackScore=-1;uint64_t ackHash=0;int before=fork.a.accepted+fork.a.rejected;for(;n<horizon;n++){bool done=fork.step(query,sequential);if(ackOffset<0&&fork.a.accepted+fork.a.rejected>before){ackOffset=n;ackScore=fork.a.pressure;ackHash=fingerprint(0,fork.w);}if(done){++n;break;}}
 return {fork.finished,fork.a.lost,fork.a.peak,fork.a.pressure,fork.a.spent-prior,n,fork.a.accepted,fork.a.rejected,fork.w.sample().state.root.z,ackOffset,ackScore,ackHash};
}
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):0;unsigned who=argc>2?atoi(argv[2]):8;bool media=argc>3;if(mode<0||mode>4||who>9)return 2;assert(teef_human::load());
 World scene(2);const World*query=&scene;
 ri::Floor floor=[&](double x,double z){return query->floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};ri::GroundControl policy;policy.expected=floor;BalanceWalker live(who,who%2,floor,policy,field);
 Run r(scene,live);query=&r.world;r.a.deniedSerial=mode==3?1:0;
 bool sequential=mode==1;bool noSignal=mode==2;bool reactive=mode==4;
 antix::Cadence cadence;uint64_t rev=1;int actionsMoving=0,actionTicks=0,predSteps=0,decisions=0,frames=0;bool held=false;int lastResolved=0,lastStart=-1;
 double gapMin=1e3;uint64_t verts=0;
 std::ofstream log("trace.csv"),ev("reviews.csv");log<<std::setprecision(17)<<"tick,x,z,speed,score,credits,active,accepted,rejected,spent,action_arm,curl,gesture_ticks,pose_hash,mesh_gap,review,source0,source1,source2,source3\n";ev<<"tick,score,credits,wait_peak,success_peak,failure_peak,wait_lost,success_lost,failure_lost,choice,work,ok_ack_offset,ok_ack_score,ok_ack_hash,fail_ack_offset,fail_ack_score,fail_ack_hash\n";
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});std::unique_ptr<Screen>screen;FILE*pipe=nullptr;std::vector<unsigned char>rgb;
 if(media){screen=std::make_unique<Screen>();rgb.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -vf \"drawtext=text='ANTIX 0.5 / FICTIONAL ARCADE PRESSURE':fontcolor=white:fontsize=24:x=26:y=12,drawtext=text='Four rival score timers vs one moving agent | blue credits, orange pressure':fontcolor=white:fontsize=16:x=26:y=42,drawtext=text='PRESSURE / LIMIT 22':fontcolor=white:fontsize=14:x=410:y=82,drawtext=text='CREDITS':fontcolor=white:fontsize=14:x=245:y=108,drawtext=text='GREEN / SIGNAL ACTIVE':fontcolor=white:fontsize=14:x=250:y=124\" -an -c:v libx264 -preset fast -crf 25 -threads 2 -pix_fmt yuv420p -movflags +faststart capture.mp4","w");assert(pipe);}
 for(int t=0;t<1500;t++){
  const auto&pre=r.w.sample().state;double load=std::clamp(r.a.pressure/18.,0.,1.);auto p=cadence.update(t,{rev,.3,0.,0.,load,pre.swing>=0&&pre.phase>=.5&&pre.phase<.9});
  if(!noSignal&&!r.a.active&&r.a.credits>0&&t-lastStart>12){
   bool choose=false;
   if(reactive){choose=r.a.pressure>=14;}
   else if(p.kind!=antix::Review::None){
    auto old=fingerprint(0,r.w);auto oldArena=r.a;auto oldQuery=query;
    auto wait=predict(r,query,false,false,sequential,p.horizon);
    auto ok=predict(r,query,true,false,sequential,p.horizon);
    auto fail=predict(r,query,true,true,sequential,p.horizon);
    assert(old==fingerprint(0,r.w)&&query==oldQuery&&r.a.tick==oldArena.tick&&r.a.credits==oldArena.credits&&r.a.pressure==oldArena.pressure&&r.a.active==oldArena.active);
    // Score policy only. Preserve limited credit unless the projected scoreboard nears the limit.
    // No action is selected from target geometry; the outcome feedback is observed at acknowledgement.
    choose=wait.peak>=14&&ok.peak<wait.peak&&!ok.lost&&(!fail.lost||wait.lost);
    int work=wait.steps+ok.steps+fail.steps;predSteps+=work;decisions++;
    ev<<t<<','<<r.a.pressure<<','<<r.a.credits<<','<<wait.peak<<','<<ok.peak<<','<<fail.peak<<','<<wait.lost<<','<<ok.lost<<','<<fail.lost<<','<<choose<<','<<work<<','<<ok.ackOffset<<','<<ok.ackScore<<','<<ok.ackHash<<','<<fail.ackOffset<<','<<fail.ackScore<<','<<fail.ackHash<<'\n';
   }
   if(choose){r.a.begin();lastStart=t;}
  }
  bool active=r.a.active!=0;bool done=r.step(query,sequential);
  if(r.a.accepted+r.a.rejected!=lastResolved){lastResolved=r.a.accepted+r.a.rejected;rev++;}
  auto state=r.w.sample().state;auto pose=r.w.pose();const auto&m=r.w.multiState();
  if(active){actionTicks++;if(state.velocity.flat()>.2)actionsMoving++;}
  fr->eye=pose.root+V{0,1,2};std::vector<V>pts;teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*fr,pose,who,true);teef_human::taskSurfaceAudit=nullptr;assert(teef_human::groundAudit.valid);verts+=pts.size();
  double gap=1e3;for(auto b:r.world.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}gap=std::min(gap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}gapMin=std::min(gapMin,gap);
  log<<t<<','<<state.root.x<<','<<state.root.z<<','<<state.velocity.flat()<<','<<r.a.pressure<<','<<r.a.credits<<','<<r.a.active<<','<<r.a.accepted<<','<<r.a.rejected<<','<<r.a.spent<<','<<m.arm[1]<<','<<m.curl[1]<<','<<m.gestureTicks<<','<<fingerprint(0,r.w)<<','<<gap<<','<<(int)p.kind<<','<<r.a.sources[0]<<','<<r.a.sources[1]<<','<<r.a.sources[2]<<','<<r.a.sources[3]<<'\n';
  if(media&&(t==0||t*24/60!=(t-1)*24/60)){teef_human::contactAuditOnly=false;screen->render(r.world,r.route.plan,pose,who,finish,rgb);
    auto rect=[&](int X,int Y0,int W,int H,int R,int G,int B){for(int y=Y0;y<Y0+H;y++)for(int x=X;x<X+W;x++){size_t j=3*(y*1280+x);rgb[j]=R;rgb[j+1]=G;rgb[j+2]=B;}};
    rect(0,0,1280,74,16,32,41);rect(22,81,370,18,32,45,50);rect(22,81,int(370.*r.a.pressure/Arena::limit),18,230,155,77);
    for(int k=0;k<6;k++)rect(22+k*36,106,30,14,k<r.a.credits?76:40,k<r.a.credits?163:55,k<r.a.credits?230:65);
    for(int k=0;k<4;k++)rect(1040+k*42,81,32,7,210,138,63);
    if(active)rect(22,125,210,8,90,210,151);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());frames++;}
  if(done)break;
 }
 if(pipe)assert(pclose(pipe)==0);
 std::cout<<"mode="<<mode<<" win="<<r.finished<<" lost="<<r.a.lost<<" ticks="<<r.a.tick<<" pressure="<<r.a.pressure<<" peak="<<r.a.peak<<" spent="<<r.a.spent<<" accepted="<<r.a.accepted<<" rejected="<<r.a.rejected<<" moving_action_ticks="<<actionsMoving<<" action_ticks="<<actionTicks<<" proposal_steps="<<predSteps<<" reviews="<<decisions<<" physical_rejected="<<r.bad<<" mesh_vertices="<<verts<<" mesh_gap="<<gapMin<<" frames="<<frames<<" texmat="<<(screen?screen->samples:0)<<" rays="<<(screen?screen->rays:0)<<"\n";
 return gapMin>0&&r.bad==0?0:3;
}

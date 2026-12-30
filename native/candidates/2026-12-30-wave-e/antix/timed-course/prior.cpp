#include <iostream>
#include "fixture.hpp"
#include "antix.hpp"
#include <cstring>
using antix::Status;
static constexpr P finish{0,0,6.2};
static constexpr double stepDt=1./60.;
struct QueryScope {
 const World*&slot;const World*prior;
 QueryScope(const World*&s,const World*w):slot(s),prior(s){slot=w;}
 ~QueryScope(){slot=prior;}
 QueryScope(const QueryScope&)=delete;
};
struct Route {
 Planner plan;int lane=0,stage=0;bool possible=true;P goal;
 Route(World&w,P root,int c):lane(c),goal{c?1.6:-1.6,0,3.55}{
  if(root.z>3.4){stage=1;goal=finish;}
  possible=plan.replan(w,root,goal);
 }
 P command(World&w,P root){
  if(stage==0&&(root-goal).flat()<.18){stage=1;goal=finish;possible=plan.replan(w,root,goal);}
  return possible?plan.command(w,root,goal):P{};
 }
};
uint64_t mix(uint64_t h,uint64_t v){for(int i=0;i<8;i++){h^=(v>>(i*8))&255;h*=1099511628211ull;}return h;}
uint64_t bits(double d){uint64_t b;std::memcpy(&b,&d,sizeof b);return b;}
uint64_t fingerprint(uint64_t h,const BalanceWalker&w){
 const auto&s=w.sample().state;
 for(double x:{s.root.x,s.root.y,s.root.z,s.velocity.x,s.velocity.y,s.velocity.z,s.yaw,s.pelvis,s.phase,s.dual,s.motionWeight,s.feet[0].p.x,s.feet[0].p.y,s.feet[0].p.z,s.feet[1].p.x,s.feet[1].p.y,s.feet[1].p.z})h=mix(h,bits(x));
 for(uint64_t x:{s.steps,s.blockedTicks,s.limitedTicks,uint64_t(s.swing+1),uint64_t(s.feet[0].planted),uint64_t(s.feet[1].planted),w.rejected})h=mix(h,x);
 const auto&m=w.multiState();if(m.enabled){for(double x:{m.arm[0],m.arm[1],m.curl[0],m.curl[1],m.neckYaw,m.neckPitch,m.ocularYaw,m.ocularPitch,m.vergence,m.posture,m.allowance,m.gazeError})h=mix(h,bits(x));h=mix(h,m.inspectTicks);h=mix(h,m.gestureTicks);h=mix(h,m.epoch);h=mix(h,m.inspectSide);h=mix(h,m.completedInspection);h=mix(h,m.completedGesture);const auto&ps=w.physical();for(auto q:ps.points){h=mix(h,bits(q.x));h=mix(h,bits(q.y));h=mix(h,bits(q.z));}}
 return h;
}
struct Monitor {
 antix::Estimate e;int stagnant=0;P previous{};uint64_t priorRejected;
 Monitor(int c,const BalanceWalker&w):previous(w.sample().state.root),priorRejected(w.rejected){e.candidate=c;e.trace=14695981039346656037ull;e.clearance=1e3;}
 bool step(World&world,World&known,Route&r,BalanceWalker&w){
  auto root=w.sample().state.root;P desire=r.command(known,root);if(!r.possible){e.status=Status::Blocked;return true;}
  w.step({desire},stepDt);auto s=w.sample().state;
  ++e.ticks;e.trace=fingerprint(e.trace,w);e.effort+=(s.root-previous).len()+.1*(s.velocity.flat()*s.velocity.flat())*stepDt;
  e.progress=s.root.z;
  for(auto b:world.objects)e.clearance=std::min(e.clearance,world.distance(s.root,b));
  stagnant=(s.root-previous).flat()<.00015?stagnant+1:0;previous=s.root;
  if(e.clearance<.60||w.rejected!=priorRejected||stagnant>90){e.status=Status::Blocked;return true;}
  if(r.stage==1&&(s.root-finish).flat()<.15){e.status=Status::Feasible;return true;}
  return false;
 }
};
static antix::Estimate project(const World&observed,const World*&query,const BalanceWalker&live,int candidate,int ticks){
 // Snapshot read scope. All motion/gait/fusion/turn/balance state is copied.
 // No live time, physics, pose drawing, input/output or random state advanced.
 World frozen=observed;QueryScope scope(query,&frozen);
 BalanceWalker fork=live;Route r(frozen,fork.sample().state.root,candidate);Monitor m(candidate,fork);
 for(int i=0;i<ticks;i++)if(m.step(frozen,frozen,r,fork))return m.e;
 m.e.status=Status::Horizon;return m.e;
}
const char*label(Status s){switch(s){case Status::Feasible:return "feasible";case Status::Blocked:return "blocked";case Status::Horizon:return "horizon";default:return "unknown";}}
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):0;unsigned who=argc>2?atoi(argv[2]):8;bool media=argc>3;
 if(mode<0||mode>10||who>9)return 2;assert(teef_human::load());
 // Mode0 left shelf; 1 mirrored; 2 flat; 3 no Antix baseline;
 // 4 newly changed observed shelf at tick 70; 5 urgent; 6 arrival outside prediction horizon.
 World live(mode==1||mode==7||mode==10?1:mode==2?2:mode==8?3:0),observed=(mode==7||mode==10)?World(0):live;const World*query=&live;
 ri::Floor floor=[&](double x,double z){return query->floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};
 ri::GroundControl policy;policy.expected=floor;BalanceWalker w(who,who%2,floor,policy,field);
 uint64_t version=1;std::ofstream pred("estimates.csv"),trace("actual.csv");pred<<std::setprecision(17)<<"version,candidate,status,ticks,trace,progress,effort,clearance,total_budget,choice,delegated\n";
 trace<<std::setprecision(17)<<"tick,version,candidate,x,y,z,steps,rejected,predicted_trace,actual_trace,status,mesh_clearance,vx,vy,vz,yaw,pelvis,phase,dual,motion_weight,foot0x,foot0y,foot0z,foot1x,foot1y,foot1z,blocked_ticks,limited_ticks,swing,planted0,planted1\n";
 auto select=[&](){auto before=fingerprint(0,w);auto d=antix::estimate(version,{mode==3?0:2400,mode==6?40:1200,mode==5},[&](int c,int n){return project(observed,query,w,c,n);},mode==9);assert(query==&live&&before==fingerprint(0,w));
  for(auto&e:d.rp)pred<<version<<','<<e.candidate<<','<<label(e.status)<<','<<e.ticks<<','<<e.trace<<','<<e.progress<<','<<e.effort<<','<<e.clearance<<','<<d.used<<','<<(d.preference?*d.preference:-1)<<','<<d.delegated<<'\n';
  return d;};
 auto d=select();int cand=d.preference.value_or(0);Route route(observed,w.sample().state.root,cand);Monitor m(cand,w);
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});std::unique_ptr<Screen>screen;FILE*pipe=nullptr;std::vector<unsigned char> rgb;
 if(media){screen=std::make_unique<Screen>();rgb.resize(1280*720*3);pipe=popen("ffmpeg -v error -y -f rawvideo -pix_fmt rgb24 -s 1280x720 -r 24 -i - -an -c:v libx264 -pix_fmt yuv420p -preset fast -crf 24 -threads 2 -movflags +faststart capture.mp4","w");assert(pipe);}
 uint64_t meshVerts=0;double minGap=1e3;int count=0,frames=0;bool complete=false;
 for(int t=0;t<1500;t++){
  if((mode==4&&t==15)||(mode==7&&t==70)){live.variant=1;observed=live;version++;d=select();cand=d.preference.value_or(0);route=Route(observed,w.sample().state.root,cand);m=Monitor(cand,w);}
  bool hold=(!d.preference||!antix::valid(d.rp[cand],version))&&mode!=3&&mode!=5;bool end=false; if(hold){w.step({P{}},stepDt);m.e.status=Status::Unknown;++m.e.ticks;m.e.trace=fingerprint(m.e.trace,w);end=m.e.ticks>=120;}else end=m.step(live,observed,route,w);auto s=w.sample().state;auto p=w.pose();
  fr->eye=p.root+V{0,1,2};std::vector<V>pts;teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*fr,p,who,true);teef_human::taskSurfaceAudit=nullptr;assert(teef_human::groundAudit.valid);
  meshVerts+=pts.size();double gap=1e3;
  // Whole emitted mesh AABB separation from central box (sampled, not CCD).
  for(auto b:live.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}
   gap=std::min(gap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}minGap=std::min(minGap,gap);
  trace<<t<<','<<version<<','<<cand<<','<<s.root.x<<','<<s.root.y<<','<<s.root.z<<','<<s.steps<<','<<w.rejected<<','<<d.rp[cand].trace<<','<<m.e.trace<<','<<label(m.e.status)<<','<<gap<<','<<s.velocity.x<<','<<s.velocity.y<<','<<s.velocity.z<<','<<s.yaw<<','<<s.pelvis<<','<<s.phase<<','<<s.dual<<','<<s.motionWeight<<','<<s.feet[0].p.x<<','<<s.feet[0].p.y<<','<<s.feet[0].p.z<<','<<s.feet[1].p.x<<','<<s.feet[1].p.y<<','<<s.feet[1].p.z<<','<<s.blockedTicks<<','<<s.limitedTicks<<','<<s.swing<<','<<s.feet[0].planted<<','<<s.feet[1].planted<<'\n';count++;
  if(media&&(t==0||t*24/60!=(t-1)*24/60)){teef_human::contactAuditOnly=false;screen->render(live,route.plan,p,who,finish,rgb);assert(fwrite(rgb.data(),1,rgb.size(),pipe)==rgb.size());frames++;}
  if(end){complete=m.e.status==Status::Feasible;break;}
 }
 if(pipe)assert(pclose(pipe)==0);
 std::cout<<"mode="<<mode<<" actor="<<who<<" complete="<<complete<<" ticks="<<count<<" final_version="<<version<<" candidate="<<cand<<" projected="<<label(d.rp[cand].status)<<" projected_ticks="<<d.rp[cand].ticks<<" actual_slice_ticks="<<m.e.ticks<<" match="<<(d.rp[cand].trace==m.e.trace&&d.rp[cand].ticks==m.e.ticks)<<" actual="<<label(m.e.status)<<" mesh_vertices="<<meshVerts<<" mesh_clearance="<<minGap<<" frames="<<frames<<" texmat_samples="<<(screen?screen->samples:0)<<" rays="<<(screen?screen->rays:0)<<"\n";
 return minGap>0?0:3;
}

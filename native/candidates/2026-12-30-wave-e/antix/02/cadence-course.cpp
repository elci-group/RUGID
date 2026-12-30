#define main prior_antix_main
#include "antix-course.cpp"
#undef main
#include "cadence.hpp"
using antix::Review;
struct Forecast {
 int tick=-1,used=0; uint64_t rev=0; Status outcome=Status::Unknown;
 std::vector<P> roots; std::vector<uint64_t> hashes;
};
Forecast localforecast(const World&known,const World*&query,const BalanceWalker&live,const Route&route,const Monitor&prior,int t,uint64_t v,int horizon,bool hold){
 World frozen=known;QueryScope scope(query,&frozen);BalanceWalker fork=live;Route r=route;Monitor m=prior;
 Forecast f;f.tick=t;f.rev=v;
 for(int i=0;i<horizon;i++){
  bool stop=false;if(hold)fork.step({P{}},stepDt);else stop=m.step(frozen,frozen,r,fork);
  f.used++;f.roots.push_back(fork.sample().state.root);f.hashes.push_back(fingerprint(0,fork));if(stop){f.outcome=m.e.status;return f;}
 }
 f.outcome=Status::Horizon;return f;
}
// Observed heightfield only. A broad prospective terrain window samples multiple possible footholds,
// not the actual concealed geometry; fixture observation is supplied, not an optical model.
double demand(const World&obs,P root,double speed){
 double reach=1.5*std::clamp(speed,.55,1.10);
 double spread=0;for(double z=.15;z<=reach+.10;z+=.15)for(double x:{-1.4,-.7,0.,.7,1.4}){
  double a=obs.terrain(x,root.z+z),b=obs.terrain(x,root.z+z+.10);
  spread=std::max(spread,std::abs(a-b));
 }return std::clamp(spread/.15,0.,1.);
}
const char*reviewname(Review r){return r==Review::Strategic?"strategic":r==Review::Local?"local":"none";}
int main(int argc,char**argv){
 int mode=argc>1?atoi(argv[1]):0;unsigned who=argc>2?atoi(argv[2]):8;
 if(mode<0||mode>7||who>9)return 2;assert(teef_human::load());
 // flat, observed rough, early flip, late flip, hidden flip, mirrored, urgent
 World live(mode==0||mode==7?2:mode==4||mode==5?1:0),received=mode==4?World(0):live,known=received;const World*query=&live;
 ri::Floor floor=[&](double x,double z){return query->floor(x,z);};std::function<float(V)> field=[&](V p){return float(floor(p.x,p.z));};
 ri::GroundControl policy;policy.expected=floor;BalanceWalker w(who,who%2,floor,policy,field);
 antix::Cadence cadence;uint64_t revision=1,accepted=0;int cand=0;Route route(known,w.sample().state.root,cand);Monitor m(cand,w);
 antix::Decision d;Forecast forecast;bool hold=false;int holding=0,local=0,strategic=0,proposal=0,match=0,compare=0,done=0;double residual=0,maxResidual=0,minGap=1e3;uint64_t verts=0;
 std::ofstream events("reviews.csv"),out("live.csv");events<<"tick,review,period,horizon,received,accepted,load,residual,candidate,hold,local_status,proposal_ticks,late_step,phase_advanced,uncertainty,urgency\n";
 out<<std::setprecision(17)<<"tick,received,accepted,candidate,hold,x,y,z,state_hash,predicted_hash,prediction_valid,review,period,load,mesh_gap\n";
 auto park=std::make_unique<Park>();auto fr=std::make_unique<Frame>(*park,Frame::DistrictProbeTag{});
 for(int t=0;t<1500;t++){
  if((mode==2&&t==15)||(mode==3&&t==70)){live.variant=1;received=live;++revision;}
  const auto& pre=w.sample().state;double load=demand(received,pre.root,pre.velocity.flat());double urgency=mode==6?1.:0.,uncertainty=mode==7?.65:0.;bool late=pre.swing>=0&&pre.phase>=.5&&pre.phase<=.9;
  auto p=cadence.update(t,{revision,load,uncertainty,std::clamp(residual/.10,0.,1.),urgency,late});int used=0;
  if(p.kind==Review::Strategic){
   strategic++;accepted=p.revision;known=received;auto before=fingerprint(0,w);
   d=antix::estimate(accepted,{2400,1200,mode==6},[&](int c,int n){return project(known,query,w,c,n);});
   used+=d.used;assert(before==fingerprint(0,w)&&query==&live);cand=d.preference.value_or(0);
   route=Route(known,w.sample().state.root,cand);m=Monitor(cand,w);hold=!d.preference&&mode!=6;holding=0;
  }
  if(p.kind!=Review::None){
   if(p.kind==Review::Local)local++;
   auto before=fingerprint(0,w);forecast=localforecast(known,query,w,route,m,t,accepted,p.horizon,hold);
   assert(before==fingerprint(0,w)&&query==&live);used+=forecast.used;proposal+=used;
   // A known local obstruction prompts a conservative stop, unless already delegated to urgent ordinary control.
   // Never promote an incomplete horizon to proof of reaching goal.
   if(forecast.outcome==Status::Blocked&&mode!=6&&!hold){hold=true;holding=0;forecast=localforecast(known,query,w,route,m,t,accepted,p.horizon,true);proposal+=forecast.used;used+=forecast.used;}
   events<<t<<','<<reviewname(p.kind)<<','<<p.period<<','<<p.horizon<<','<<revision<<','<<accepted<<','<<load<<','<<residual<<','<<cand<<','<<hold<<','<<label(forecast.outcome)<<','<<used<<','<<late<<','<<p.phaseAdvanced<<','<<uncertainty<<','<<urgency<<'\n';
   residual=0.;
  }
  bool end=false;if(hold){w.step({P{}},stepDt);++holding;}else end=m.step(live,known,route,w);
  auto s=w.sample().state;auto pose=w.pose();uint64_t actual=fingerprint(0,w);
  int idx=t-forecast.tick;bool valid=forecast.rev==revision&&idx>=0&&idx<int(forecast.hashes.size());
  uint64_t expected=valid?forecast.hashes[idx]:0;
  if(valid){compare++;match+=expected==actual;residual=std::max(residual,(s.root-forecast.roots[idx]).len());maxResidual=std::max(maxResidual,residual);}
  fr->eye=pose.root+V{0,1,2};std::vector<V>pts;teef_human::contactAuditOnly=true;teef_human::taskSurfaceAudit=&pts;teef_human::draw(*fr,pose,who,true);teef_human::taskSurfaceAudit=nullptr;assert(teef_human::groundAudit.valid);verts+=pts.size();
  double gap=1e3;for(auto b:live.objects){double minx=1e6,maxx=-1e6,minz=1e6,maxz=-1e6;for(auto v:pts){minx=std::min(minx,double(v.x));maxx=std::max(maxx,double(v.x));minz=std::min(minz,double(v.z));maxz=std::max(maxz,double(v.z));}gap=std::min(gap,std::hypot(std::max({0.,minx-b.x-b.hx,b.x-b.hx-maxx}),std::max({0.,minz-b.z-b.hz,b.z-b.hz-maxz})));}minGap=std::min(minGap,gap);
  out<<t<<','<<revision<<','<<accepted<<','<<cand<<','<<hold<<','<<s.root.x<<','<<s.root.y<<','<<s.root.z<<','<<actual<<','<<expected<<','<<valid<<','<<reviewname(p.kind)<<','<<p.period<<','<<load<<','<<gap<<'\n';
  if(end||holding>=120){done=end&&m.e.status==Status::Feasible;std::cout<<"mode="<<mode<<" ticks="<<t+1<<" complete="<<done<<" local="<<local<<" strategic="<<strategic<<" proposal="<<proposal<<" compare="<<compare<<" exact="<<match<<" residual="<<maxResidual<<" mesh_vertices="<<verts<<" gap="<<minGap<<" held="<<hold<<" candidate="<<cand<<"\n";break;}
 }
 return minGap>0?0:3;
}

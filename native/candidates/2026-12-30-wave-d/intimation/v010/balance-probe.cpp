#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
struct Stats{double min=1e9,max=0,sum=0,sq=0,path=0,maxA=0,maxJ=0,j2=0,contactError=0,capError=0,comFore=0,comLat=0,stopError=0,pitch=0,grip=0;int n=0,jN=0,low=0;};
int main(){assert(teef_human::load());for(unsigned who:{3u,8u})for(double payload:{0.,8.})for(int mode:{0,1}){
 ri::Floor floor=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=floor;std::function<float(V)> query=[](V){return 0.f;};
 BalanceWalker w(who,who%2,floor,policy,query,payload,mode!=0);
 Stats a;ri::P pv{},pa{};auto&initial=w.balancePhysical();double initCom=initial.com.z-initial.root.z;
 for(int t=0;t<480;t++){
  auto prior=w.sample().state;double y=std::clamp((t-240)*.009,0.,1.2);ri::P target=t<60||t>=420?ri::P{}:ri::P{1.25*sin(y),0,1.25*cos(y)};auto&s=w.step({target},1./60.);auto&n=s.state;auto&p=w.balancePhysical();
  double v=n.velocity.flat();ri::P av=(n.velocity-pv)*60.,jv=(av-pa)*60.;pv=n.velocity;pa=av;
  if(t>=120&&t<235){a.n++;a.sum+=v;a.sq+=v*v;a.min=std::min(a.min,v);a.max=std::max(a.max,v);a.low+=v<.4;}
  if(t>=60&&t<420){a.maxA=std::max(a.maxA,av.flat());a.maxJ=std::max(a.maxJ,jv.flat());a.j2+=jv.flat()*jv.flat();a.jN++;}
  if(t>=60&&t<240)a.path+=(n.root-prior.root).flat();
  ri::P com{p.com.x,0,p.com.z};ri::P contactTarget=com-av*(p.height/9.81);a.contactError+=(contactTarget-projectSupport(p.hull,contactTarget)).flat();
  ri::P cp=com+n.velocity*sqrt(p.height/9.81);a.capError+=(cp-projectSupport(p.hull,cp)).flat();
  if(t>=430){a.stopError+=hypot(p.com.x-p.cop.x,p.com.z-p.cop.z);a.comFore+=p.com.z-n.root.z;a.comLat+=p.com.x-n.root.x;}
  a.pitch=std::max(a.pitch,std::abs(double(w.pose().torsoPitch)));a.grip=std::max(a.grip,p.gripError);
 }
 auto&s=w.sample().state;double avg=a.sum/a.n;
 printf("actor=%u payload=%.1f mode=%d steps=%llu rejects=%llu blocked=%llu limited=%llu speedMean=%.9g speedMin=%.9g speedMax=%.9g speedStd=%.9g low=%d path=%.9g accel=%.9g jerkRms=%.9g jerkPeak=%.9g COPError=%.9g captureError=%.9g staticCOMCOP=%.9g staticCOMFore=%.9g staticCOMLat=%.9g maxPitch=%.9g maxGrip=%.9g initCom=%.9g finalSpeed=%.9g\n",who,payload,mode,(unsigned long long)s.steps,(unsigned long long)w.rejected,(unsigned long long)s.blockedTicks,(unsigned long long)s.limitedTicks,avg,a.min,a.max,sqrt(std::max(0.,a.sq/a.n-avg*avg)),a.low,a.path,a.maxA,sqrt(a.j2/a.jN),a.maxJ,a.contactError/480,a.capError/480,a.stopError/50,a.comFore/50,a.comLat/50,a.pitch,a.grip,initCom,s.velocity.flat());fflush(stdout);
}}

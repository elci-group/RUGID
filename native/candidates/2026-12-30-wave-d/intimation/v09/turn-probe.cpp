#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
int main(){
 assert(teef_human::load());assert(teef_human::orientationBankValid());
 for(int sign:{-1,1})for(int mode:{0,1}){
  ri::Floor floor=[](double,double){return 0.;};ri::GroundControl policy;policy.expected=floor;std::function<float(V)> actual=[](V){return 0.f;};
  SensorWalker w(8,0,floor,policy,actual,735.,mode!=0);
  double maxYawRate=0,maxLockLag=0,maxTrunk=0,maxHead=0,inside=0,outside=0;int innerSteps=0,outerSteps=0;unsigned locks=0;double maxStepYaw=0,firstYaw=0,lastYaw=0,eff=0;
  for(int t=0;t<480;t++){
   double goal=sign*std::clamp((t-90)*.008,0.,1.57);auto old=w.sample().state;
   ri::P cmd=t<20||t>430?ri::P{}:ri::P{1.25*sin(goal),0,1.25*cos(goal)};auto&s=w.step({cmd},1./60.);
   maxYawRate=std::max(maxYawRate,std::abs(ri::angle(s.state.yaw-old.yaw))*60.);
   if(t==90)firstYaw=s.state.yaw;if(t==400)lastYaw=s.state.yaw;
   auto p=w.pose();maxHead=std::max(maxHead,double(std::abs(p.headYaw)));maxTrunk=std::max(maxTrunk,double(std::abs(p.torsoYaw)));
   for(int k=0;k<2;k++){auto a=old.feet[k],b=s.state.feet[k];
    if(a.planted&&b.planted){assert(a.heading==b.heading&&(a.p-b.p).len()==0);locks++;maxLockLag=std::max(maxLockLag,std::abs(ri::angle(s.state.yaw-b.heading)));}
    maxStepYaw=std::max(maxStepYaw,std::abs(ri::angle(b.heading-a.heading))*60.);
   }
   if(s.planned&&s.state.swing>=0&&t>100&&t<270){int k=s.state.swing;if(k==(sign>0?1:0)){inside+=(s.state.end-s.state.start).flat();innerSteps++;}else{outside+=(s.state.end-s.state.start).flat();outerSteps++;}}
   if(s.state.turn.enabled)eff=std::max(eff,std::abs(s.state.turn.turnEffort[1]-s.state.turn.turnEffort[0]));
  }
  auto&s=w.sample().state;
  printf("sign=%d turn=%d steps=%llu root=(%.6f,%.6f) first=%.6f yaw=%.6f maxYawRate=%.7f maxFootYawRate=%.7f lockLag=%.7f maxHead=%.7f maxTrunk=%.7f innerSteps=%d outerSteps=%d inside=%.7f outside=%.7f turnEff=%.7f locks=%u rejected=%llu\n",sign,mode,(unsigned long long)s.steps,s.root.x,s.root.z,firstYaw,lastYaw,maxYawRate,maxStepYaw,maxLockLag,maxHead,maxTrunk,innerSteps,outerSteps,inside/std::max(1,innerSteps),outside/std::max(1,outerSteps),eff,locks,(unsigned long long)w.rejected);
 }
}

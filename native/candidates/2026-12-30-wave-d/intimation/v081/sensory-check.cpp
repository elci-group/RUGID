#include <render.hpp>
#include <human-render.hpp>
#include "profiles.hpp"
#include "native-sensory.hpp"
#include "fixtures.hpp"
#include <cassert>
#include <cstdio>
void Frame::lensBand(int,int){}
struct Case {int timing=3;double amplitude=.023;bool forecast=false,noise=false;int missing=-1;double age=0;};
int main(){
 assert(teef_human::load());
 double allShift=0;for(int mode=0;mode<10;mode++){
  Case c;if(mode==0)c.amplitude=0;if(mode==1){c.amplitude=0;c.noise=true;}if(mode==2)c.forecast=true;
  if(mode==4)c.timing=17;if(mode==5)c.missing=int(ri::SenseChannel::ObservedTerrain);
  if(mode==6)c.missing=int(ri::SenseChannel::JointPoseVelocity);if(mode==7)c.missing=int(ri::SenseChannel::PlantarLoadContact);if(mode==8)c.age=.25;if(mode==9)c.missing=int(ri::SenseChannel::HeadOrientation);
  GroundFixture field{3};field.amplitude=c.amplitude;if(c.forecast){field.active=true;field.centre={-.077,0,.70};}
  ri::Floor ground=[&](double x,double z){return field.h(x,z);};ri::GroundControl policy;policy.expected=[&](double x,double z){return c.forecast?ground(x,z):0.;};
  std::function<float(V)> actual=[&](V p){return float(ground(p.x,p.z));};SensorWalker w(8,0,ground,policy,actual,735.);
  int start=-1,trigger=-1,detect=-1,ready=-1,response=-1,landing=-1;ri::P plan{};double yaw=0,maxShift=0,peak=0,confidence=0,lastShift=0;unsigned ticks=0,knownTicks=0,unknown=0,regionTicks=0;
  for(int t=0;t<240;t++){
   SenseAvailability mask;if(c.missing>=0)mask.enabled[c.missing]=false;if(c.age>0)mask.age[unsigned(ri::SenseChannel::ObservedTerrain)]=c.age;
   if(c.noise)mask.terrainNoise=(t%2?.009:-.009);
   auto old=w.sample().state;auto&s=w.step({{0,0,t<180?1.25:0.}},1./60.,mask);auto&a=w.advice();auto&f=w.observations();
   if(s.planned&&start<0&&s.state.swing>=0){start=t;plan=s.state.end;yaw=s.state.headingEnd;}
   if(!c.forecast&&trigger<0&&start>=0&&t>=start+c.timing&&s.state.swing>=0){field.active=true;field.centre=plan+ri::rotate({.008,0,.04},yaw);field.yaw=yaw;trigger=t;}
   if(a.detected&&detect<0)detect=t;if(a.ready&&ready<0)ready=t;if(s.state.responseTicks&&response<0)response=t;
   if(s.state.steps>0&&landing<0){landing=t;lastShift=(s.state.feet[s.state.next^1].p-plan).flat();}
   if(s.state.swing>=0&&s.state.steps==0)maxShift=std::max(maxShift,(s.state.end-s.state.originalEnd).flat());
   if(s.state.steps==0){peak=std::max(peak,a.residual);confidence=std::max(confidence,a.reliability);}
   if(a.known)knownTicks++;else unknown++;for(auto q:f.regions)if(q.known)regionTicks++;
   for(int k=0;k<2;k++)if(old.feet[k].planted&&s.state.feet[k].planted)assert((old.feet[k].p-s.state.feet[k].p).len()==0&&old.feet[k].heading==s.state.feet[k].heading);
   auto packets=w.catalogue();assert(packets.size()==28);for(auto q:packets){assert(q.signal.sane());if(!q.signal.known)assert(q.signal.value==0&&q.signal.velocity==0&&q.signal.confidence==0);}
   // No fictitious touch, finger tracking or jaw feedback is exported.
   for(unsigned j=7;j<=14;j++)assert(!packets[j].signal.known);
   if(s.state.swing>=0)assert(!packets[5+s.state.swing].signal.known);
   ticks++;
  }
  auto&s=w.sample().state;
  assert(w.rejected==0&&s.steps>4);
  if(mode<=2||mode==4||mode==5||mode==8)assert(maxShift<1e-9&&response<0);
  if(mode==0||mode==2||mode==5||mode==8)assert(detect<0);
  if(mode==1)assert(ready<0);
  if(mode==2)assert(s.plannedShifts>0);
  if(mode==3){allShift=maxShift;assert(allShift>.010&&ready-detect>=9);}
  if(mode==4)assert(s.deferredSteps>=1);
  if(mode==6||mode==7||mode==9)assert(maxShift>0&&maxShift<allShift);
  printf("mode=%d start=%d trigger=%d detect=%d ready=%d response=%d landing=%d finalShift=%.9g maxShift=%.9g peak=%.9g conf=%.9g steps=%llu observedTicks=%u unknown=%u regionKnown=%u responses=%llu plannedShifts=%llu deferred=%llu rejected=%llu\n",mode,start,trigger,detect,ready,response,landing,lastShift,maxShift,peak,confidence,(unsigned long long)s.steps,knownTicks,unknown,regionTicks,(unsigned long long)s.responseTicks,(unsigned long long)s.plannedShifts,(unsigned long long)s.deferredSteps,(unsigned long long)w.rejected);
 }
}

#include "fixtures.hpp"
#include "profiles.hpp"
#include <cassert>
#include <cstdio>
int main(){
 double early=-1,middle=-1;for(int timing:{0,3,9,17,23,103}){ // trigger tick within a swing; 0 means already expected at planning
  GroundFixture f{3};if(timing==103)f.amplitude=.001;int trigger=timing%100;ri::Floor actual=[&](double x,double z){return f.h(x,z);};ri::GroundControl policy;policy.expected=[&](double x,double z){return timing==0?f.h(x,z):0;};
  ri::Gait g(ri::profiles[8],actual,&policy);g.reset();int injected=-1,detected=-1,start=-1,firstResponse=-1,landed=-1;unsigned step=0;ri::P plan{};double yaw=0,maxDiff=0;
  // Expected feature lies near first forward foothold.
  if(timing==0){f.active=true;f.centre={-.077,0,.70};}
  double maxStep=0;for(int t=0;t<240;t++){
   auto old=g.state();auto s=g.step({{0,0,t<170?1.25:0.}},1./60.);auto &q=s.state;
   if(s.planned&&start<0&&q.swing>=0){printf("start timing=%d phase=%g target %.4f %.4f\n",timing,q.phase,q.end.x,q.end.z);start=t;plan=q.end;yaw=q.headingEnd;step=q.steps;}
   if(timing>0&&injected<0&&start>=0&&t>=start+trigger&&q.swing>=0&&q.steps==step){f.active=true;f.centre=plan+ri::rotate({.008,0,.04},yaw);f.yaw=yaw;injected=t;}
   if(q.detected&&detected<0)detected=t;
   if(q.responseTicks&&firstResponse<0)firstResponse=t;
   if(q.swing>=0)maxDiff=std::max(maxDiff,(q.end-q.originalEnd).flat());
   for(int k=0;k<2;k++){if(old.feet[k].planted&&q.feet[k].planted)assert((q.feet[k].p-old.feet[k].p).len()==0&&q.feet[k].heading==old.feet[k].heading);if(t>0)maxStep=std::max(maxStep,(q.feet[k].p-old.feet[k].p).len());}
   if(q.steps>step&&start>=0&&landed<0){landed=t;double shift=(q.feet[q.next^1].p-plan).flat();printf("FIRST timing=%d injected=%d detected=%d response=%d landed=%d planShift=%.5f discrepancy=%.5f maxDiff=%.5f finalShift=%.5f late=%llu planned=%llu maxStep=%.5f\n",timing,injected,detected,firstResponse,landed,0.,q.discrepancy,maxDiff,shift,(unsigned long long)q.lateDefer,(unsigned long long)q.plannedShifts,maxStep);}
   if(t==239)printf("END timing=%d steps=%llu z=%.3f observed=%d responseTicks=%llu late=%llu deliberate=%llu blocked=%llu deferredSteps=%llu\n",timing,(unsigned long long)q.steps,q.root.z,q.detected,(unsigned long long)q.responseTicks,(unsigned long long)q.lateDefer,(unsigned long long)q.plannedShifts,(unsigned long long)q.blockedTicks,(unsigned long long)q.deferredSteps);
  }
  assert(landed>start&&maxStep<.075);
  if(timing==0)assert(g.state().plannedShifts>0&&firstResponse<0);
  if(timing==3){early=maxDiff;assert(early>.009&&firstResponse-detected>=9);}
  if(timing==9){middle=maxDiff;assert(middle>0.002&&middle<early);}
  if(timing==17||timing==23){assert(maxDiff<1e-6&&firstResponse<0&&g.state().deferredSteps>=1);}
  if(timing==103){assert(detected<0&&firstResponse<0&&maxDiff<1e-7);}
 }
 printf("PASS predicted selection, delayed early>mid correction, late deferral, sub-deadband rejection\n");
}

#include "rugid/normal_turn.hpp"
#include <iostream>
#include <iomanip>
#include <limits>
using namespace normal_turn;
using std::abs;
int main(){
 size_t checks=0,steps=0,locks=0,clamped=0;double maxMirror=0,maxStep=0,maxWorkResidual=0;
 auto check=[&](bool yes){++checks;if(!yes)throw std::logic_error("failed check "+std::to_string(checks));};
 auto close=[&](double x,double y){double d=abs(x-y);maxMirror=std::max(maxMirror,d);check(d<1e-12);};
 State L{},R{};
 // Continuous routine paths: straight, gentle circle left, broader arc, opposite
 // curve, slowing, straight exit. Contact fixture is a periodic continuous stride.
 auto input=[](int i){Command c;
 c.dt=1./120;c.speed=(i>=1800&&i<2400)?.80:1.2;
 c.curvature=i<240?0:i<960?.62:i<1440?.24:i<2160?-.50:0;
 for(int f=0;f<2;f++){
  double t=((i+f*60)%120)/120.; double stance=.62;
  c.feet[f]={t<stance,t<stance?0:(t-stance)/(1.-stance)};
 }
 return c;};
 double maxrate=0,lead=0;int steady=0;
 for(int i=0;i<3000;i++){
  auto c=input(i),r=c;r.curvature=-c.curvature;std::swap(r.feet[0],r.feet[1]);
  auto a=advance(L,c),b=advance(R,r);
  close(a.next.pelvis,-b.next.pelvis);close(a.next.trunk,-b.next.trunk);close(a.next.head,-b.next.head);
  close(a.next.roll,-b.next.roll);close(a.next.curvature,-b.next.curvature);close(a.next.speed,b.next.speed);
  close(a.requestedYawRate,-b.requestedYawRate);close(a.realisedYawRate,-b.realisedYawRate);
  check(abs(a.next.pelvis-L.pelvis)<=c.dt*1.8*.65+1e-14);
  check(abs(a.next.speed-L.speed)<=1.2*c.dt+1e-14);
  check(abs(a.next.curvature-L.curvature)<=1.25*c.dt+1e-14);
  check(abs(a.next.trunk-L.trunk)<=1.65*c.dt+1e-14&&abs(a.next.head-L.head)<=2.1*c.dt+1e-14);
  check(abs(a.realisedYawRate)<=abs(a.requestedYawRate)+1e-14&&range(a.supportCompatibility,0,1));
  if(a.supportCompatibility<1)clamped++;
  double sums[4]={};maxrate=std::max(maxrate,abs(a.realisedYawRate));
  for(int f=0;f<2;f++){
   auto x=a.feet[f],y=b.feet[1-f]; close(x.worldYaw,-y.worldYaw);
   close(x.travelScale,y.travelScale);close(x.stanceFraction,y.stanceFraction);
   close(x.support,y.support);close(x.turningEffort,y.turningEffort);close(x.travelEffort,y.travelEffort);close(x.supportedTurningShare,y.supportedTurningShare);
   check(range(x.support,0,1)&&range(x.turningEffort,0,1)&&range(x.travelEffort,0,1)&&range(x.supportedTurningShare,0,1));
   if(c.feet[f].planted){++locks;check(x.worldYaw==L.footYaw[f]);}else {
    check(x.support==0&&x.supportedTurningShare==0);
    maxStep=std::max(maxStep,abs(x.worldYaw-L.footYaw[f]));check(maxStep<=1.7*c.dt+1e-14);
   }
   sums[0]+=x.turningEffort;sums[1]+=x.travelEffort;sums[2]+=x.support;sums[3]+=x.supportedTurningShare;
  }
  for(double f:sums){maxWorkResidual=std::max(maxWorkResidual,abs(f-1));check(abs(f-1)<1e-14);}
  if(i>480&&i<960&&a.realisedYawRate>.1){
   check(a.feet[0].travelScale<a.feet[1].travelScale&&a.feet[0].stanceFraction>a.feet[1].stanceFraction);
   check(a.feet[0].turningEffort>a.feet[1].turningEffort&&a.feet[1].travelEffort>a.feet[0].travelEffort);
   ++steady;
   lead=std::max(lead,a.next.head-a.next.trunk);
  }
  L=a.next;R=b.next;++steps;
 }
 check(steady>180&&lead>0);
 // Hold both planted for an authored delayed transition; turning cannot spin the
 // feet and must reduce realised yaw rate rather than using unsupported heading.
 State hold{};Command hc;hc.curvature=.65;
 for(int i=0;i<1200;i++)hold=advance(hold,hc).next;
 auto blocked=advance(hold,hc);
 check(blocked.requestedYawRate>.1&&blocked.realisedYawRate<blocked.requestedYawRate*.01);
 check(blocked.next.footYaw[0]==0&&blocked.next.footYaw[1]==0);
 // Exact opt-out state even when optional turn fields are deliberately missing.
 Command disabled;disabled.enabled=false;disabled.speed=std::numeric_limits<double>::quiet_NaN();
 auto opt=advance(L,disabled);
 check(opt.next.speed==L.speed&&opt.next.curvature==L.curvature&&opt.next.pelvis==L.pelvis&&opt.next.trunk==L.trunk&&opt.next.head==L.head&&opt.next.roll==L.roll&&opt.next.footYaw==L.footYaw);
 int reject=0;
 auto invalid=[&](Command q){try{advance(L,q);}catch(const std::invalid_argument&){++reject;return;}throw std::logic_error("invalid accepted");};
 auto q=input(0);q.speed=-1;invalid(q);
 q=input(0);q.dt=0;invalid(q);
 q=input(0);q.curvature=1.;invalid(q);
 q=input(0);q.track=0;invalid(q);
 q=input(0);q.feet[0]={false,2};invalid(q);
 q=input(0);q.feet={FootSample{false,.5},FootSample{false,.5}};invalid(q);
 q=input(0);q.feet[0]={true,.5};invalid(q);
 check(reject==7);
 // Exact deterministic result for a checkpoint-like resume via full explicit state.
 State a{},b{};for(int i=0;i<3000;++i)a=advance(a,input(i)).next;
 for(int i=0;i<1700;++i)b=advance(b,input(i)).next;
 auto restored=b;
 for(int i=1700;i<3000;++i)restored=advance(restored,input(i)).next;
 check(a.speed==restored.speed&&a.curvature==restored.curvature&&a.pelvis==restored.pelvis&&a.trunk==restored.trunk&&a.head==restored.head&&a.roll==restored.roll&&a.footYaw==restored.footYaw);
 std::cout<<std::setprecision(17)<<"PASS checks="<<checks<<" mirrored_ticks="<<steps<<" planted_lock_checks="<<locks
 <<" curve_compatibility_reduced_ticks="<<clamped<<" max_mirror_residual="<<maxMirror
 <<" max_normalized_share_residual="<<maxWorkResidual<<" max_swing_frame_yaw="<<maxStep
 <<" max_achieved_yaw_rate="<<maxrate<<" max_head_lead_trunk_rad="<<lead
 <<" supported_steady_left_samples="<<steady<<" blocked_yaw_ratio="<<blocked.realisedYawRate/blocked.requestedYawRate
 <<" invalid_rejects="<<reject<<" exact_replay_ticks=1300\n";
}

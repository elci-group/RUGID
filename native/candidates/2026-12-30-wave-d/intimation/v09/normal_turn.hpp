#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>
namespace normal_turn {
// Ordinary, gentle walking in artist/rig coordinates. No physical tissue data.
// Left = 0, right = 1. Yaw is positive toward the left. All yaw radians,
// world coordinates, unwrapped across +/-pi. Distances m; time sec.
struct FootSample { bool planted=true; double swingProgress=0; };
struct Command {
 double dt=1./120, speed=1.2, curvature=0, track=.18;
 std::array<FootSample,2> feet{};
 bool enabled=true;
};
struct State {
 double speed=0, curvature=0, pelvis=0,trunk=0,head=0,roll=0;
 std::array<double,2> footYaw{};
};
struct FootOutput {
 double worldYaw=0, travelScale=1, stanceFraction=.62, support=0;
 double turningEffort=0, travelEffort=0, supportedTurningShare=0;
};
struct Result {
 State next;
 double requestedYawRate=0, realisedYawRate=0, supportCompatibility=1;
 std::array<FootOutput,2> feet{};
};
inline void require(bool ok,const char* what){if(!ok)throw std::invalid_argument(what);}
inline bool range(double x,double a,double b){return std::isfinite(x)&&a<=x&&x<=b;}
inline double approaching(double old,double target,double maxDelta) {
 return old+std::clamp(target-old,-maxDelta,maxDelta);
}
inline double smooth(double x){x=std::clamp(x,0.,1.);return x*x*(3.-2.*x);}
inline Result advance(const State&s,const Command&c) {
 Result out;out.next=s;
 for(int i=0;i<2;++i)out.feet[i].worldYaw=s.footYaw[i];
 if(!c.enabled)return out; // no pose or state updates when disabled
 require(range(c.dt,.001,.05)&&range(c.speed,0.,1.8)&&range(c.curvature,-.65,.65)
 &&range(c.track,.10,.36),"normal walking inputs");
 require(range(s.speed,0.,1.8)&&range(s.curvature,-.65,.65)
 &&range(s.pelvis,-1e8,1e8)&&range(s.trunk,-1e8,1e8)&&range(s.head,-1e8,1e8)
 &&range(s.roll,-.3,.3),"turn state");
 int count=0;
 for(int i=0;i<2;++i){
  require(range(s.footYaw[i],-1e8,1e8)&&range(c.feet[i].swingProgress,0.,1.),"foot sample");
  require(!c.feet[i].planted||c.feet[i].swingProgress==0,"plant and swing conflict");
  count+=c.feet[i].planted?1:0;
 }
 require(count>0,"walking needs at least one planted foot");
 auto& n=out.next;
 n.curvature=approaching(s.curvature,c.curvature,1.25*c.dt);
 const double speedTarget=c.speed/(1.+.35*std::abs(n.curvature));
 n.speed=approaching(s.speed,speedTarget,1.2*c.dt);
 out.requestedYawRate=n.speed*n.curvature;
 // As a lock approaches an authored yaw-quality window for a walking rig,
 // taper body-turn progress; do not spin the existing plant or invent a contact.
 // This is a geometric compatibility gate, not anatomical/tissue restriction.
 double compatibility=1;
 for(int i=0;i<2;++i)if(c.feet[i].planted){
  const double lag=(s.pelvis-s.footYaw[i])*(out.requestedYawRate>=0?1:-1);
  compatibility=std::min(compatibility,1.-smooth((lag-.38)/.45));
 }
 out.supportCompatibility=compatibility;
 out.realisedYawRate=out.requestedYawRate*compatibility;
 n.pelvis=s.pelvis+c.dt*out.realisedYawRate;
 const double lookRate=out.requestedYawRate;
 // Head gaze forecasts future heading, torso anticipates less; world yaw updates
 // are rate limited (not direct offsets added to the prior frame).
 n.trunk=approaching(s.trunk,n.pelvis+lookRate*.13,1.65*c.dt);
 n.head=approaching(s.head,n.pelvis+lookRate*.34,2.10*c.dt);
 n.roll=approaching(s.roll,std::clamp(n.speed*out.realisedYawRate/9.81,-.16,.16),.65*c.dt);
 const double k=n.speed>1e-6?out.realisedYawRate/n.speed:0.;
 const double bias=k/.65;
 const double desiredBias=n.curvature/.65;
 for(int i=0;i<2;++i){
  const double side=i==0?1.:-1.;
  const bool plant=c.feet[i].planted;
  if(!plant){
   const double t=c.feet[i].swingProgress;
   // Reorient an unloaded foot only, with gently faster tracking mid swing.
   const double maxRate=(.4+1.3*std::sin(3.14159265358979323846*t))*c.dt;
   n.footYaw[i]=approaching(s.footYaw[i],n.pelvis+out.realisedYawRate*(.22+.28*(1.-t)),maxRate);
  }
  auto& f=out.feet[i];
  f.worldYaw=n.footYaw[i]; f.travelScale=1.-side*k*c.track*.5;
  f.stanceFraction=.62+side*.04*bias;
  f.support=plant?1./count:0.;
  // Separate normalized across-foot virtual channels: the inside side guides
  // heading slightly more; outside travels farther. Shares describe requested
  // ordinary animation effort, not named muscle use or absolute force.
  f.turningEffort=.5+side*.10*desiredBias;
  f.travelEffort=.5-side*.06*bias;
  f.supportedTurningShare=f.support*f.turningEffort;
 }
 // Normalized supported turning contribution, independent of intended allocation.
 // If one foot is unloaded the remaining plant holds all the observed support.
 const double turnSupport=out.feet[0].supportedTurningShare+out.feet[1].supportedTurningShare;
 for(auto& f:out.feet)f.supportedTurningShare/=turnSupport;
 return out;
}
}

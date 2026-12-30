// Included from gait.hpp outside the ri namespace. Ordinary locomotor bridge.
// normal_turn uses left-positive heading; RUGID motion basis uses +X toward
// geometric right. Native geometric foot lanes k0/k1 correspond to turn L/R,
// while the separate source-proxy catalogue labels negative X as .R.
#pragma once
#include "normal_turn.hpp"
namespace ri{
struct TurnAdvice {
 bool enabled=false;double yaw=0,plannedYaw=0,rate=0,speed=0,curvature=0,trunk=0,head=0,roll=0,compatibility=1;
 std::array<double,2> heading{},toeOut{},travel{{1,1}},stance{{.62,.62}},turnEffort{{.5,.5}},travelEffort{{.5,.5}};
};
inline double wrapTurn(double x){return std::remainder(x,6.28318530717958647692);}
inline double unwrapNear(double angle,double prev){return prev+wrapTurn(angle-prev);}
class TurnBridge{
 normal_turn::State state_{};bool ready_=false;double requestedSpeed_=0.;
public:
 template<class Accepted,class Intent>
 TurnAdvice propose(const Accepted&s,const Intent&i,double dt,double track){
  TurnAdvice a;a.enabled=true;
  double acceptedYaw=-s.yaw;
  if(!ready_){state_.pelvis=state_.trunk=state_.head=acceptedYaw;for(int k=0;k<2;k++)state_.footYaw[1-k]=-s.feet[k].heading;state_.speed=s.velocity.flat();ready_=true;}
  state_.pelvis=unwrapNear(acceptedYaw,state_.pelvis);state_.speed=s.velocity.flat(); // accepted host state is authoritative
  for(int k=0;k<2;k++)state_.footYaw[1-k]=unwrapNear(-s.feet[k].heading,state_.footYaw[1-k]);
  const double desiredSpeed=std::clamp(i.velocity.flat(),0.,1.45);
  const double goal=desiredSpeed>.065?std::atan2(i.velocity.x,i.velocity.z):s.yaw;
  const double diff=wrapTurn(goal-s.yaw);
  normal_turn::Command c;c.dt=dt;c.speed=desiredSpeed;c.track=std::clamp(track,.10,.36);
  // Future heading is a voluntary proposal. At zero speed do not spin on two
  // committed plants or request an ankle axial rotation.
  c.curvature=desiredSpeed>.065?std::clamp(-diff/(std::max(.38,state_.speed)*.76),-.65,.65):0.;
  for(int k=0;k<2;k++)c.feet[1-k]={s.feet[k].planted,s.feet[k].planted?0.:s.phase};
  auto out=normal_turn::advance(state_,c);state_=out.next;
  // Keep planned voluntary pace distinct from realised support-limited pace.
  // Otherwise a short stance constraint resets the command ramp every tick,
  // progressively shrinking subsequent strides. Runtime feasibility still
  // controls accepted translations and observed speed is fed into the arc.
  requestedSpeed_=normal_turn::approaching(requestedSpeed_,desiredSpeed/(1.+.35*std::abs(out.next.curvature)),1.2*dt);
  a.yaw=wrapTurn(-out.next.pelvis);a.rate=-out.realisedYawRate;a.speed=desiredSpeed>.065?std::max(.10,requestedSpeed_):requestedSpeed_;
  a.curvature=-out.next.curvature; // accepted acceleration remains independently bounded
  // No overshoot when the requested tangent is reached. Residual steering is
  // removed smoothly by subsequent curvature states, not accumulated as yaw.
  double dy=wrapTurn(a.yaw-s.yaw);
  if(desiredSpeed<=.065){dy=0;a.rate=0;}
  else if(dy*diff>0&&std::abs(dy)>std::abs(diff)){dy=diff;a.rate=dy/dt;}
  a.yaw=wrapTurn(s.yaw+dy);a.plannedYaw=wrapTurn(a.yaw+std::clamp(a.rate*.44,-.38,.38));
  a.trunk=wrapTurn(-out.next.trunk);a.head=wrapTurn(-out.next.head);a.roll=out.next.roll;a.compatibility=out.supportCompatibility;
  for(int k=0;k<2;k++){
   a.heading[k]=wrapTurn(-out.feet[1-k].worldYaw);a.toeOut[k]=(k==0?-1.:1.)*(.025+.035*std::abs(a.curvature)/.65)*std::min(1.,a.speed/.35); // source semantic mapping
   // Curve arc length is a geometric movement-frame quantity. k0 is negative X; k1 positive X. Do not reverse inside/outside by confusing source semantic labels with this frame.
   a.travel[k]=out.feet[k].travelScale;a.stance[k]=out.feet[k].stanceFraction;a.turnEffort[k]=out.feet[k].turningEffort;a.travelEffort[k]=out.feet[k].travelEffort;
  }
  return a;
 }
 template<class Accepted>
 void commit(const Accepted&s){if(!ready_)return;state_.pelvis=unwrapNear(-s.yaw,state_.pelvis);state_.speed=s.velocity.flat();for(int k=0;k<2;k++)state_.footYaw[1-k]=unwrapNear(-s.feet[k].heading,state_.footYaw[1-k]);}
};
}

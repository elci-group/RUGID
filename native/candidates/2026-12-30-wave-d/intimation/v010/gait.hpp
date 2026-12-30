#pragma once
// RUGID ordinary-locomotion intimation candidate. Art/waypoint navigation only;
// targets are proposals and actual character motion is constrained by supports.
#include <array>
#include "point-equivalence.hpp"
#include "sensorimotor.hpp"
#include "native-turn.hpp"
#include "balance-fields.hpp"
#include <cmath>
#include <algorithm>
#include <functional>
#include <stdexcept>
#include <cstdint>
namespace ri {
constexpr double pi=3.14159265358979323846;
struct P{double x=0,y=0,z=0;P operator+(P a)const{return {x+a.x,y+a.y,z+a.z};}P operator-(P a)const{return {x-a.x,y-a.y,z-a.z};}P operator*(double t)const{return {x*t,y*t,z*t};}P operator/(double t)const{return *this*(1/t);}double dot(P a)const{return x*a.x+y*a.y+z*a.z;}double len()const{return std::sqrt(dot(*this));}double flat()const{return std::hypot(x,z);}bool finite()const{return std::isfinite(x)&&std::isfinite(y)&&std::isfinite(z);}};
inline P lerp(P a,P b,double t){return a+(b-a)*t;}
inline double clamp(double a,double lo,double hi){return std::clamp(a,lo,hi);}
inline double angle(double x){return std::remainder(x,2*pi);}
inline P rotate(P p,double yaw){double c=std::cos(yaw),s=std::sin(yaw);return {p.x*c+p.z*s,p.y,p.z*c-p.x*s};}
inline P limit(P a,double max){auto l=a.flat();return l>max?a*(max/l):a;}
inline double smooth(double t){t=clamp(t,0,1);return t*t*t*(10+t*(-15+6*t));}
struct Leg{P hip,ankle;double upper,lower,sole;};
struct Profile{std::array<Leg,2> leg;double hipmean()const{return .5*(leg[0].hip.y+leg[1].hip.y);}bool valid()const{for(auto &l:leg)if(!l.hip.finite()||!l.ankle.finite()||!(l.upper>.2&&l.upper<.8&&l.lower>.2&&l.lower<.8&&l.sole>=.02&&l.sole<.22))return false;return true;}};
using Floor=std::function<double(double,double)>;
#include "terrain-policy.hpp"
struct Intent{P velocity;}; // world x/z velocity proposal; no action verb determines outcome
struct Foot{P p,anchor;bool planted=true;double heading=0;};
struct State{P root,velocity;double yaw=0,pelvis=0,phase=0,duration=.43,dual=0,motionWeight=0;std::array<Foot,2> feet;int swing=-1,next=0;P start,end;double headingStart=0,headingEnd=0,pathRoof=0,lastDt=1./60.;uint64_t steps=0,blockedTicks=0,limitedTicks=0,plannedShifts=0,responseTicks=0,lateDefer=0,deferredSteps=0;P originalEnd{},correctedEnd{},memoryCentre{};Patch expectation{};double observedFor=0,discrepancy=0,startTransfer=0,planOffset=0;TurnAdvice turn{};BalanceAdvice balance{};P acceptedAcceleration{},commandAcceleration{};double selectedTurnLead=0,selectedSwingTime=0;bool preparing=false,detected=false,response=false,memoryValid=false;bool ready=false,settling=false;};
inline double phaseOf(const State&s){if(s.swing>=0)return (s.swing==0?.60:.10)+.40*s.phase;return (s.next==0?.50:0.)+.10*clamp(s.dual/.10,0,1);}
struct Sample{State state;std::array<P,2> hips;bool constrained=false,planned=false,landed=false;std::array<P,2> groundNormal{};std::array<double,2> groundHeight{};};
class Gait{
 Profile profile_;State st_;Floor floor_;const GroundControl*control_=nullptr;
 double ground(P p)const{double f=floor_(p.x,p.z);if(!std::isfinite(f))throw std::invalid_argument("invalid floor");return f;}
 P hip(P root,double yaw,double pelvis,int k)const{P p=rotate(profile_.leg[k].hip,yaw);return {root.x+p.x,pelvis+p.y-profile_.hipmean(),root.z+p.z};}
 double supportSpeed(const State&s,P desired)const{
  const double speed=desired.flat();if(speed<.065)return speed;
  P dir=desired/speed;double avail=1e3;
  // Forecast support reach through the remaining swing, rather than putting the root against a hard reach limit.
  for(int k=0;k<2;k++)if(s.feet[k].planted){
   const Leg&l=profile_.leg[k];P h=hip(s.root,s.yaw,s.pelvis,k);P a=h-s.feet[k].p;a.y=0;
   const double minPelvis=ground(s.root)+profile_.hipmean()-.10;const double dy=minPelvis+l.hip.y-profile_.hipmean()-s.feet[k].p.y;const double radius2=(l.upper+l.lower-.008)*(l.upper+l.lower-.008)-dy*dy;
   if(radius2<=0)return 0;
   const double proj=a.dot(dir),disc=proj*proj+radius2-a.dot(a);
   if(disc<0)return 0;
   avail=std::min(avail,std::max(0.,-proj+std::sqrt(disc)));
  }
  const double rem=std::max(.035,(s.swing>=0?s.duration*(1-s.phase):std::max(.01,.10-s.dual)));
  // Safety reserve is an artistic stepping budget, never a material/tissue failure limit.
  const double usable=std::max(0.,avail-.022);
  return std::min(speed,std::min(std::sqrt(2*2.8*usable),usable/rem+.04));
 }
 double obstacleSpeed(P root,P desired)const{
  double speed=desired.flat();if(speed<.065)return speed;P dir=desired/speed;P side{dir.z,0,-dir.x};double base=ground(root);
  // Local ordinary walking corridor only. Braking distance measured against a hard rise/drop,
  // not a guarantee of navigation around objects.
  auto blocked=[&](double d){for(double offset:{-.105,0.,.105}){P q=root+dir*d+side*offset;double delta=ground(q)-base;if(delta>.15||delta<-.18)return true;}return false;};
  for(int j=1;j<=16;j++){double d=.05*j;if(blocked(d)){double lo=d-.05,hi=d;for(int k=0;k<12;k++){double mid=(lo+hi)*.5;if(blocked(mid))hi=mid;else lo=mid;}return std::min(speed,std::sqrt(2*2.8*std::max(0.,lo-.215)));}}
  return speed;
 }
 bool corridorSafe(P a,P b)const{
  P d=b-a;if(d.flat()<1e-10)return true;P dir=d/d.flat();P side{dir.z,0,-dir.x};double base=ground(b);
  for(double lateral:{-.10,0.,.10}){P q=b+dir*.17+side*lateral;double delta=ground(q)-base;if(delta>.15||delta<-.18)return false;}
  return true;
 }
 double nominal(P root,double speed)const{return ground(root)+profile_.hipmean()-(.015+.020*clamp(speed/1.45,0,1));}
 bool pelvisRange(P root,double yaw,const std::array<Foot,2>&feet,double&lo,double&hi)const{
  const double gr=ground(root),mean=profile_.hipmean();lo=gr+mean-.125;hi=gr+mean-.012;
  for(int k=0;k<2;k++){
   const Leg&l=profile_.leg[k];P h=hip(root,yaw,0,k);P foot=feet[k].p;const double horizontal=std::hypot(h.x-foot.x,h.z-foot.z),maxL=l.upper+l.lower-.002;
   if(horizontal>=maxL)return false;
   hi=std::min(hi,foot.y-h.y+std::sqrt(maxL*maxL-horizontal*horizontal));
   // torso support remains above both feet; avoids folded or reversed leg configurations.
   lo=std::max(lo,foot.y-h.y+.42*(l.upper+l.lower));
  }
  return lo<=hi;
 }
 bool feasible(State&next,const State&old,double speed,double dt)const{
  double lo,hi;if(!pelvisRange(next.root,next.yaw,next.feet,lo,hi))return false;
  // A bounded vertical transition; if this candidate cannot maintain support, reject root/swing advancement.
  lo=std::max(lo,old.pelvis-.60*dt);hi=std::min(hi,old.pelvis+.60*dt);
  if(lo>hi)return false;
  double leg=.5*(profile_.leg[0].upper+profile_.leg[0].lower+profile_.leg[1].upper+profile_.leg[1].lower);double mix=clamp((speed/leg-1.25)/.42,0,1);double bob=pe::sample(pe::hip,phaseOf(next),mix,true).y*leg*next.motionWeight;
  next.pelvis=clamp(nominal(next.root,speed)+bob,lo,hi);
  for(int k=0;k<2;k++){
   auto h=hip(next.root,next.yaw,next.pelvis,k);const auto&l=profile_.leg[k];auto len=(h-next.feet[k].p).len();
   if(len>l.upper+l.lower-.001999||len<std::abs(l.upper-l.lower)+.00001)return false;
  }
  return true;
 }
 bool plan(State&n,P desired,const TurnAdvice*turn=nullptr,const BalanceAdvice*balance=nullptr)const{
  if(n.swing!=-1||desired.flat()<.065)return false;
  int k=n.next;const auto&l=profile_.leg[k];P f=n.feet[k].p;
  double speed=desired.flat(),duration=.52-.10*clamp(speed/1.45,0,1);P dir=desired/speed;
  double desiredYaw=std::atan2(dir.x,dir.z);
  if(balance)duration=.405-.040*clamp(speed/.95,0,1);
  if(turn){duration*=clamp((1.-turn->stance[k])/.38,.88,1.12);desiredYaw=turn->plannedYaw;dir=rotate({0,0,1},angle(n.yaw+.55*angle(desiredYaw-n.yaw)));}
  // Narrow stance gradually on each newly planted step, keeping native left/right identity.
  P lateral=rotate({l.hip.x*.74,0,0},desiredYaw);
  const double lead=(balance?clamp(.15+speed*(duration+.13),.23,.59):std::min(.66,.29+speed*duration*.72))*(turn?turn->travel[k]:1.);
  bool found=false;P target{};double roof=0;
  Floor expectationField=[&](double x,double z){return n.memoryValid&&std::hypot(x-n.memoryCentre.x,z-n.memoryCentre.z)<.45?ground({x,0,z}):control_->expected(x,z);};
  for(double factor:{1.,.85,.7,.55,.4,.25}){
   P q=n.root+lateral+dir*(lead*factor);if(balance)q=q+P{balance->stepX,0,balance->stepZ};P raw=q;
   if(control_&&!control_->select(expectationField,q,desiredYaw,q))continue;
   q.y=ground(q)+l.sole;
   if(std::abs(ground(q)-ground(f))>.13)continue; // no climbing/jumping in ordinary walk layer
   double high=std::max(ground(q),ground(f));for(int j=1;j<12;j++)high=std::max(high,ground(lerp(f,q,j/12.)));
   if(high>std::max(ground(q),ground(f))+.045)continue; // reject intervening raised obstruction rather than tunnel
   auto h=hip(n.root+dir*(speed*duration*.60*factor),desiredYaw,nominal(n.root,speed)-.045,k);
   if((h-q).len()>l.upper+l.lower-.006)continue;
   if((q-f).flat()<.035)continue;
   target=q;roof=high;found=true;if(turn){n.selectedTurnLead=(q-n.root).dot(dir);n.selectedSwingTime=duration;}
   if(control_){n.originalEnd=target;n.correctedEnd=target;n.expectation=control_->patch(expectationField,q,desiredYaw);n.detected=n.response=false;n.observedFor=n.discrepancy=0;n.planOffset=(q-raw).flat();if(n.planOffset>.001)n.plannedShifts++;}
   break;
  }
  if(!found)return false;
  n.headingStart=n.feet[k].heading;n.headingEnd=angle(desiredYaw+(turn?turn->toeOut[k]:0.));n.swing=k;n.settling=false;n.phase=0;n.duration=duration;n.start=f;n.end=target;n.pathRoof=roof;n.feet[k].planted=false;return true;
 }
 bool planSettle(State&n) const {
  if(n.swing>=0||n.steps==0||n.velocity.flat()>.065)return false;
  int k=-1;double biggest=.09;P target{};
  for(int i=0;i<2;i++){const auto&l=profile_.leg[i];P q=n.root+rotate({l.hip.x*.82,0,.015},n.yaw);q.y=ground(q)+l.sole;
   if(std::abs(ground(q)-ground(n.feet[i].p))>.08||!corridorSafe(n.feet[i].p,q))continue;
   double d=(q-n.feet[i].p).flat();if(d>biggest){biggest=d;k=i;target=q;}
  }
  if(k<0)return false;
  if(control_){n.originalEnd=target;n.correctedEnd=target;n.expectation=control_->patch(control_->expected,target,n.yaw);n.detected=n.response=false;n.observedFor=n.discrepancy=0;}
  n.headingStart=n.feet[k].heading;n.headingEnd=n.yaw;n.swing=k;n.settling=true;n.phase=0;n.duration=.32;n.start=n.feet[k].p;n.end=target;n.feet[k].planted=false;return true;
 }
 P swingAt(const State&s,double ph)const{
  double t=clamp(ph,0,1),q=s.settling?smooth(t):.22*smooth(t)+.78*pe::curve(pe::swingProgress,t);P p=lerp(s.start,s.end,q);const Leg&l=profile_.leg[s.swing];
  double lift=s.settling?.045*std::pow(std::sin(pi*t),2):(.78*pe::curve(pe::swingLift,t)*(l.upper+l.lower)+.22*.070*std::pow(std::sin(pi*t),2));
  p.y=std::max(p.y,ground(p)+l.sole)+lift;
  if(t<=1e-12)p=s.start;
  if(t>=1-1e-12)p=s.end;
  return p;
 }
public:
 explicit Gait(Profile p,Floor f,const GroundControl*control=nullptr):profile_(p),floor_(std::move(f)),control_(control){if(!profile_.valid()||!floor_)throw std::invalid_argument("profile");if(control_&&(!control_->expected||!std::isfinite(control_->deadband)||!std::isfinite(control_->delay)||!std::isfinite(control_->maxShift)||control_->deadband<0||control_->delay<0||control_->delay>.5||control_->maxShift<0||control_->maxShift>.09))throw std::invalid_argument("terrain control");}
 const State& state()const{return st_;}
 void reset(P root={},double yaw=0){
  if(!root.finite()||!std::isfinite(yaw))throw std::invalid_argument("reset");
  root.y=ground(root);st_=State{};st_.root=root;st_.yaw=angle(yaw);st_.ready=true;st_.dual=.10;
  for(int k=0;k<2;k++){P p=root+rotate({profile_.leg[k].ankle.x,0,profile_.leg[k].ankle.z},st_.yaw);p.y=ground(p)+profile_.leg[k].sole;st_.feet[k]={p,p,true,st_.yaw};}
  double lo,hi;if(!pelvisRange(root,st_.yaw,st_.feet,lo,hi))throw std::invalid_argument("initial supports not reachable");st_.pelvis=clamp(nominal(root,0),lo,hi);
 }
 Sample step(Intent intent,double dt,const MotorAdvice*advice=nullptr,const TurnAdvice*turn=nullptr,const BalanceAdvice*balance=nullptr){
  // Bounded tick contract. Rejected inputs do not change state.
  if(!(dt>0&&dt<=.05&&std::isfinite(dt))||!intent.velocity.finite()||std::abs(intent.velocity.y)>1e-8)throw std::invalid_argument("ordinary horizontal intent/tick");
  if(!st_.ready)reset();
  State old=st_,proposal=old;P desired=limit(intent.velocity,1.45);
  if(turn){proposal.turn=*turn;double speed=desired.flat()>.065?std::min(turn->speed,desired.flat()):0.;desired=rotate({0,0,speed},turn->yaw);}
  else proposal.turn=TurnAdvice{};
  if(balance){proposal.balance=*balance;desired=limit(desired,balance->cruise);}
  else proposal.balance=BalanceAdvice{};bool obstacleLimited=false;double wanted=desired.flat();if(wanted>.065){double safe=obstacleSpeed(old.root,desired);obstacleLimited=safe+1e-8<wanted;desired=limit(desired,safe);}
  if(proposal.swing<0)proposal.dual=std::min(.10,old.dual+dt);
  // Explicit voluntary preload before the first step, only with ground control.
  if(control_&&old.steps==0&&old.swing<0&&desired.flat()>.065&&old.startTransfer<.10){
   proposal.startTransfer=std::min(.10,old.startTransfer+dt);proposal.preparing=true;proposal.velocity={};proposal.lastDt=dt;st_=proposal;return sample(false,false,false);
  }
  if(control_&&old.steps==0&&old.swing<0&&desired.flat()<=.065){proposal.startTransfer=std::max(0.,old.startTransfer-dt);proposal.preparing=proposal.startTransfer>0;}
  else proposal.preparing=false;
  bool planned=proposal.dual>=.10-1e-10&&plan(proposal,desired,turn,balance);
  if(!planned&&wanted<.065&&proposal.dual>=.10-1e-10)planned=planSettle(proposal);
  if(control_&&proposal.swing>=0&&!proposal.settling){
   // Read one new patch per fixed tick. No updates within solver retry loops.
   auto actual=control_->patch(floor_,proposal.originalEnd,proposal.headingEnd);
   proposal.discrepancy=control_->discrepancy(proposal.expectation,actual);
   const bool observed=advice?advice->known&&advice->detected:proposal.discrepancy>control_->deadband;
   if(observed){
    if(!proposal.detected){proposal.detected=true;proposal.observedFor=0;proposal.memoryValid=true;proposal.memoryCentre=proposal.originalEnd;}
    else proposal.observedFor+=dt;
    if(advice)proposal.observedFor=advice->observationTime;
    double remain=proposal.duration*(1-proposal.phase);
    if(advice?advice->ready:proposal.observedFor+1e-9>=control_->delay){
     if(remain>.055){P q=proposal.originalEnd;
      if(control_->select(floor_,proposal.originalEnd,proposal.headingEnd,q)){
       // Reach/remaining-time budget expands early, contracts toward contact.
       double gain=smooth(clamp((remain-.055)/.17,0,1))*(advice?advice->gain:1.);P raw=q-proposal.originalEnd;raw.y=0;
       double existing=(proposal.correctedEnd-proposal.originalEnd).flat();
       P want=proposal.originalEnd+limit(raw,std::max(existing,raw.flat()*gain));
       P delta=want-proposal.correctedEnd;delta.y=0;delta=limit(delta,.28*dt*(advice?advice->gain:1.));
       P target=proposal.correctedEnd+delta;target.y=ground(target)+profile_.leg[proposal.swing].sole;
       const auto&l=profile_.leg[proposal.swing];P h=hip(proposal.root,proposal.yaw,proposal.pelvis,proposal.swing);
       if((h-target).len()<=l.upper+l.lower+.12&&corridorSafe(proposal.feet[proposal.swing].p,target)){
        proposal.correctedEnd=target;proposal.end=target;proposal.response=delta.flat()>1e-8;if(proposal.response)proposal.responseTicks++;
       }
      }
     }else{proposal.lateDefer++;proposal.response=false;}
    }
   }else{proposal.detected=false;proposal.observedFor=0;proposal.response=false;}
  }
  if(control_&&proposal.swing>=0){double wantY=ground(proposal.end)+profile_.leg[proposal.swing].sole;proposal.end.y+=clamp(wantY-proposal.end.y,-.25*dt,.25*dt);proposal.correctedEnd.y=proposal.end.y;}
  P speedIntent=limit(desired,supportSpeed(proposal,desired));
  P targetVel=old.velocity+limit(speedIntent-old.velocity,2.8*dt);
  if(balance){
   // Finite whole-body mass + bounded generalized horizontal command.
   // Contact-informed correction is an ordinary movement proposal, not a
   // ground-force measurement: actual support constraints retain authority.
   const double maxA=balance->forceBudget/balance->mass;
   P requested=limit((speedIntent-old.velocity)/.18,maxA);
   if(balance->known&&desired.flat()>.065){P contact{balance->contactAX,0,balance->contactAZ};P residual=limit(contact-requested,.35);
    requested=limit(requested+residual*.36,maxA);}
   P ac=old.commandAcceleration+limit(requested-old.commandAcceleration,15.*dt);ac=limit(ac,maxA);
   proposal.commandAcceleration=ac;targetVel=old.velocity+ac*dt;
   // Don't coast past a stop or invert against an explicit ordinary pace goal.
   // Hard feasibility braking may override the soft smoothness objective.
   if(desired.flat()<.065){if(targetVel.dot(old.velocity)<0||targetVel.flat()<.017)targetVel={};}
   else if(targetVel.flat()>balance->cruise+.06)targetVel=limit(targetVel,balance->cruise+.06);
  }
  if(desired.flat()<1e-6&&targetVel.flat()<1e-6)targetVel={};
  double yawTarget=targetVel.flat()>.065?std::atan2(targetVel.x,targetVel.z):old.yaw;
  double dyaw=turn?angle(turn->yaw-old.yaw):clamp(angle(yawTarget-old.yaw),-1.6*dt,1.6*dt);
  if(proposal.swing==-1&&proposal.dual>=.10-1e-10&&desired.flat()>.065){ // no feasible support proposal, hold movement rather than slide
   st_.velocity={};st_.motionWeight=std::max(0.,st_.motionWeight-3*dt);st_.blockedTicks++;return sample(true,false,false);
  }
  State best=old;bool accepted=false;double bestRoot=0,bestPhase=0;
  // Prefer advancing swing time. If no valid root/swing state, reduce phase and root together; no teleportation.
  for(double phaseFactor:{1.,.75,.5,.25,0.}){
   for(double rootFactor:{1.,.875,.75,.625,.5,.375,.25,.125,0.}){
    State trial=proposal;trial.lastDt=dt;trial.motionWeight=old.motionWeight+clamp(clamp(targetVel.flat()/.65,0,1)-old.motionWeight,-3*dt,3*dt);trial.yaw=angle(old.yaw+dyaw*rootFactor);
    trial.root=old.root+targetVel*(dt*rootFactor);trial.root.y=ground(trial.root);if(!corridorSafe(old.root,trial.root))continue;
    trial.velocity=(trial.root-old.root)/dt;trial.velocity.y=0;if(balance)trial.acceptedAcceleration=(trial.velocity-old.velocity)/dt;
    if(trial.swing!=-1){trial.phase=std::min(1.,trial.phase+dt/trial.duration*phaseFactor);trial.feet[trial.swing].p=swingAt(trial,trial.phase);if(turn){
     int k=trial.swing;double goal=trial.headingEnd;
     // One contact-aware world-heading owner. The sidecar's current
     // swing estimate is rate limited; preplanned landing direction is
     // approached without snapping, including at the last contact tick.
     if(old.swing==k)goal=angle(goal+.45*angle(turn->heading[k]+turn->toeOut[k]-goal));
     double cap=(.4+1.3*sin(pi*trial.phase))*dt*phaseFactor;
     trial.feet[k].heading=angle(old.feet[k].heading+clamp(angle(goal-old.feet[k].heading),-cap,cap));
    }else trial.feet[trial.swing].heading=angle(trial.headingStart+angle(trial.headingEnd-trial.headingStart)*smooth(trial.phase));}
    if(control_&&trial.swing>=0){
     if((trial.feet[trial.swing].p-old.feet[trial.swing].p).len()>.075)continue; // bounded visible swing step
     if(trial.phase>=1-1e-10&&(!control_->patch(floor_,trial.end,trial.headingEnd).valid||std::abs(trial.end.y-ground(trial.end)-profile_.leg[trial.swing].sole)>1e-7))continue;
    }
    if(feasible(trial,old,trial.velocity.flat(),dt)){best=trial;bestRoot=rootFactor;bestPhase=phaseFactor;accepted=true;break;}
   }
   if(accepted)break;
  }
  if(!accepted){if(control_){st_.detected=proposal.detected;st_.observedFor=proposal.observedFor;st_.discrepancy=proposal.discrepancy;}st_.velocity={};st_.motionWeight=std::max(0.,st_.motionWeight-3*dt);st_.blockedTicks++;return sample(true,false,false);}
  if(best.swing!=-1&&best.phase>=1-1e-10){if(control_&&best.detected&&(advice?!advice->ready:best.observedFor<control_->delay))best.deferredSteps++;int k=best.swing;best.feet[k].p=best.end;best.feet[k].anchor=best.end;best.feet[k].planted=true;best.next=1-k;best.swing=-1;best.settling=false;best.phase=0;best.dual=0;best.steps++;}
  bool landed=best.steps>old.steps;
  bool constrained=bestRoot<.999||bestPhase<.999||obstacleLimited;
  if(constrained)best.limitedTicks++;
  if((bestRoot==0&&targetVel.flat()>.065)||(obstacleLimited&&desired.flat()<.065&&wanted>.065))best.blockedTicks++;
  st_=best;return sample(constrained,planned,landed);
 }
 Sample sample(bool constrained=false,bool planned=false,bool landed=false)const{
  Sample q{st_,{{hip(st_.root,st_.yaw,st_.pelvis,0),hip(st_.root,st_.yaw,st_.pelvis,1)}},constrained,planned,landed};
  for(int k=0;k<2;k++){P p=st_.feet[k].p;double a=.012;P n{-(ground(p+P{a,0,0})-ground(p-P{a,0,0}))/(2*a),1,-(ground(p+P{0,0,a})-ground(p-P{0,0,a}))/(2*a)};q.groundNormal[k]=n/n.len();q.groundHeight[k]=ground(p);}return q;
 }
};
}

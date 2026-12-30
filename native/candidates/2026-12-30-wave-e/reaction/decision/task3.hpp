#pragma once
// Task-level caller integration. Render input = existing BalanceWalker::pose().
// One authored bench frame, 2 supports on the same level; cause-and-effect
// state machine with fixed world anchors and explicit TAKE / PLACE intents.
namespace work011 {
enum class Stage{Rest,Reach,Secure,Lift,Hold,Transfer,Lower,Release,Withdraw,Done};
enum class Event {Tick,Take,Place};
inline const char*name(Stage s){static const char*n[]={"REST","REACH","SECURE","LIFT","HOLD","TRANSFER","LOWER","RELEASE","WITHDRAW","DONE"};return n[int(s)];}
inline float ease(float t){t=clamp(t,0.f,1.f);return t*t*t*(t*(t*6-15)+10);}
// Integrated smoothstep speed envelope: zero first/second derivative at
// both ends with a broad cruise through the curved clearance corridor. It
// avoids applying a full minimum-jerk ease twice to the same spatial arc.
inline float advance(float t){
 t=clamp(t,0.f,1.f);constexpr float r=.18f,n=1-r;
 auto head=[&](float u){u/=r;return (r/n)*(u*u*u-.5f*u*u*u*u);};
 if(t<r)return head(t);if(t>1-r)return 1-head(1-t);return (t-r*.5f)/n;
}
struct Station{V start{},dest{},right{1,0,0},forward{0,0,1},half{.125f,.101f,.112f};float lift=.13f,retract=.045f;double parcelKg=2.;bool coherent=true;};
inline Station fixture(const teef_char::BodyPose&p,unsigned who,bool mirror=false){Station o{};auto&S=teef_human::population[who].seg;float reach=10;
 for(int j:{1,22})reach=std::min(reach,(S[j+1].a-S[j].a).length()+(S[j+2].a-S[j+1].a).length());
 V mid=(p.arms[0][0]+p.arms[1][0])*.5f;o.right=p.right;o.forward=p.forward;float sign=mirror?-1.f:1.f;
 o.start=mid+p.right*(-sign*.105f*reach)+p.forward*(.82f*reach)-Y*(.58f*reach);o.dest=o.start+p.right*(sign*.37f*reach);o.lift=.31f*reach;o.retract=.047f*reach;return o;
}
struct State{Stage stage=Stage::Rest;double elapsed=0;uint64_t tick=0;bool latched[2]{};};
class Task {
 unsigned who_;Station fixture_;State state_;teef_char::BodyPose accepted_{};
 bool mirror()const{return (fixture_.dest-fixture_.start).dot(fixture_.right)<0;}
 static float duration(Stage p){
  switch(p){case Stage::Reach:return 1.43f;case Stage::Secure:return .44f;case Stage::Lift:return .78f;case Stage::Transfer:return 1.12f;case Stage::Lower:return .72f;case Stage::Release:return .43f;case Stage::Withdraw:return 1.18f;default:return 0;}
 }
 bool resolve(const State&s,const teef_char::BodyPose&base,teef_char::BodyPose&result)const{
  using namespace teef_human;if(base.tissue||base.payloadMass!=0||!base.floorQuery||!base.rollingShoe||!base.walkingHinge||!base.naturalWalk||!taskFinite(base.pelvis)||!taskFinite(base.root))return false;
  if(base.soleLift[0]>.002f||base.soleLift[1]>.002f||base.supportShare[0]<.05||base.supportShare[1]<.05)return false;
  auto p=base;p.workTask=true;p.workChain=fixture_.coherent;p.workStage=unsigned(s.stage);p.workRight=fixture_.right;p.workForward=fixture_.forward;p.workHalf=fixture_.half;
  const float f=duration(s.stage)>0?clamp(float(s.elapsed)/duration(s.stage),0.f,1.f):0.f,t=ease(f),sign=mirror()?-1.f:1.f;
  V lift=Y*fixture_.lift-fixture_.forward*fixture_.retract;float moving=0,gaze=0,look=0,twist=0,up=0;
  p.workCentre=fixture_.start;double carried=0;float a[2]{},curl[2]{.18f,.18f};
  int lead=mirror()?1:0,follow=1-lead;
  auto grip=[&](){for(int k=0;k<2;k++){a[k]=1;curl[k]=k==lead?.25f:.225f;}};
  switch(s.stage){
  case Stage::Rest:break;
  case Stage::Reach:
   gaze=ease(f/.65f);moving=ease(f/.82f);look=-.10f*gaze;twist=-.058f*sign*moving;
   a[lead]=advance((f-.10f)/.73f);a[follow]=advance((f-.22f)/.78f);
   for(int k=0;k<2;k++)curl[k]=.18f+(.045f-.18f)*ease(a[k]/.80f);break;
  case Stage::Secure:
   carried=t;moving=gaze=1;look=-.10f;twist=-.058f*sign;for(int k=0;k<2;k++){a[k]=1;curl[k]=.045f+((k==lead?.25f:.225f)-.045f)*ease(k==lead?f/.82f:(f-.17f)/.83f);}break;
  case Stage::Lift:
   carried=1;grip();moving=1-.60f*t;up=t;gaze=1-.55f*t;look=-.10f+.085f*t;twist=-.058f*sign*(1-.45f*t);p.workCentre=fixture_.start+lift*t;break;
  case Stage::Hold:
   carried=1;grip();moving=.40f;up=1;gaze=.45f;look=-.015f;twist=-.0319f*sign;p.workCentre=fixture_.start+lift;break;
  case Stage::Transfer:
   carried=1;grip();moving=.40f+.09f*sinf(pi*f)*sinf(pi*f);up=1;gaze=.45f+.23f*t;look=-.015f-.04f*t;
   twist=sign*(-.0319f+.112f*ease(std::min(1.f,f*1.25f)));p.workCentre=lerp(fixture_.start,fixture_.dest,t)+lift+Y*(.022f*sinf(pi*f)*sinf(pi*f));break;
  case Stage::Lower:
   carried=1;grip();moving=.40f+.68f*t;up=1-t;gaze=.68f+.32f*t;look=-.055f-.045f*t;twist=.0801f*sign;p.workCentre=fixture_.dest+lift*(1-t);break;
  case Stage::Release:
   carried=1-t;grip();moving=1.08f;gaze=1;look=-.10f;twist=.0801f*sign;p.workCentre=fixture_.dest;
   for(int k=0;k<2;k++)curl[k]=curl[k]+(.045f-curl[k])*ease(k==follow?f/.77f:(f-.18f)/.82f);break;
  case Stage::Withdraw:
   moving=1.08f*(1-t);gaze=1-ease((f-.20f)/.80f);look=-.10f*gaze;twist=.0801f*sign*(1-t);p.workCentre=fixture_.dest;
   a[follow]=1-advance(f/.84f);a[lead]=1-advance((f-.11f)/.89f);for(int k=0;k<2;k++)curl[k]=.045f+.135f*ease(1-a[k]);break;
  case Stage::Done:p.workCentre=fixture_.dest;break;
  }
  const float offset=(p.workCentre-(p.arms[0][0]+p.arms[1][0])*.5f).dot(p.right);
  // Phase and object offsets affect two shoulders independently. Inner/outer
  // displacement differs in the transfer. Never a fabricated scapular bone.
  p.workPitch=.31f*moving;p.workTwist=twist;
  // Use the real object's world offset, not a repeated head oscillation. The
  // next support is glanced toward just ahead of the parcel in transfer.
  V lookPoint=s.stage==Stage::Transfer?lerp(fixture_.start,fixture_.dest,ease(std::min(1.f,f*1.40f)))+lift:p.workCentre;
  V sight=lookPoint-(base.neck+Y*.09f);float dz=std::max(.04f,sight.dot(base.forward));
  float sideYaw=clamp(atan2f(sight.dot(base.right),dz),-.33f,.33f);
  p.headYaw+=.62f*sideYaw*gaze;
  p.workGaze=.47f*gaze*clamp(atan2f(-sight.y,hypotf(sight.dot(base.right),dz)),0.f,.50f);
  for(int k=0;k<2;k++){float side=k?1.f:-1.f;p.workAim[k]=a[k];p.workCurl[k]=curl[k];p.workAdvance[k]=a[k]*(.036f+.011f*moving-.10f*side*offset);p.workLift[k]=a[k]*(.007f+.010f*up-.022f*side*offset);}
  if(p.workChain){
   // Share the reach with the upper arm; do not pull the source's one-group
   // shoulder fabric forward to make up distance. At the head, retain a small
   // share of the thorax attitude in addition to the visual target.
   p.workPitch*=.77f;p.workGaze+=.15f*p.workPitch;
   for(int k=0;k<2;k++){p.workAdvance[k]*=.45f;p.workLift[k]*=.65f;}
  }
  p.workKg=fixture_.parcelKg;p.workLoadFraction=carried;
  // Quasi-static external support ledger. The bench transfers the illustrative
  // load to the two actual soles before takeoff, and reacquires it before hands
  // withdraw. No finger friction or dynamic body-force calibration is inferred.
  const double add=carried*fixture_.parcelKg*9.81;V line=p.legs[1][2]-p.legs[0][2];line.y=0;V offsetV=p.workCentre-p.legs[0][2];offsetV.y=0;
  if(line.dot(line)<.0004f)return false;double split=std::clamp(double(offsetV.dot(line)/line.dot(line)),0.,1.);
  p.bodyWeight=base.bodyWeight+add;p.supportShare[1]=(base.bodyWeight*base.supportShare[1]+add*split)/p.bodyWeight;p.supportShare[0]=1-p.supportShare[1];
  if((p.workCentre-fixture_.start).length()>1.0f||!taskFinite(p.workCentre))return false;
  for(int l=0;l<3;l++){auto q=p;if(l)fitShoeLod(q,who_,l);GroundReport r;if(!resolveGround(q,who_,l,r)||!WalkHinge::fit(q,who_)||!taskNativeSolve(q,who_,l))return false;}
  result=p;return true;
 }
public:
 uint64_t rejected=0;
 Task(unsigned who,const Station&o,const teef_char::BodyPose&base):who_(who),fixture_(o){
  if(who>=10||!(o.parcelKg>=0&&o.parcelKg<=8)||!teef_human::taskFinite(o.start)||!teef_human::taskFinite(o.dest)||!teef_human::taskFinite(o.right)||!teef_human::taskFinite(o.forward)||!teef_human::taskFinite(o.half)||
    fabsf(o.start.y-o.dest.y)>.001f||fabsf(o.right.length()-1)>.0002f||fabsf(o.forward.length()-1)>.0002f||fabsf(o.right.dot(o.forward))>.0002f||
    fabsf(o.right.y)>.0002f||fabsf(o.forward.y)>.0002f||cross(o.forward,o.right).dot(Y)<.999f||o.half.x<.09f||o.half.x>.17f||o.half.y<.075f||o.half.y>.15f||o.half.z<.092f||o.half.z>.17f||
    !(o.lift>0&&o.lift<.25f&&o.retract>=0&&o.retract<.15f)||(o.dest-o.start).length()>.40f||!resolve(state_,base,accepted_))throw std::invalid_argument("unsupported ordinary parcel station");
  // Detect out-of-reach pickup, lifted, transfer and release witnesses before
  // publishing a first pose. This is an admission check, not arbitrary-scene CCD.
  for(auto phase:{Stage::Secure,Stage::Hold,Stage::Transfer,Stage::Release}){State probe{};probe.stage=phase;probe.elapsed=duration(phase)*.53;teef_char::BodyPose tmp;if(!resolve(probe,base,tmp))throw std::invalid_argument("unreachable ordinary parcel station");}
 }
 bool retractReach(double dt,const teef_char::BodyPose&base){
 if(state_.latched[0]||state_.latched[1]||state_.stage!=Stage::Reach||!(dt>0&&dt<.034))return false;
 State n=state_;n.elapsed=std::max(0.,n.elapsed-dt);if(n.elapsed<=1e-8){n.stage=Stage::Rest;n.elapsed=0;}n.tick++;
 teef_char::BodyPose candidate;if(!resolve(n,base,candidate))return false;state_=n;accepted_=candidate;return true;
 }
 const State&state()const{return state_;}const Station&station()const{return fixture_;}const teef_char::BodyPose&pose()const{return accepted_;}
 bool step(Event event,double dt,const teef_char::BodyPose&base){
  if(!(dt>0&&dt<=1./30.+1.e-9)||!std::isfinite(dt)){++rejected;return false;}State n=state_;
  if(event==Event::Take&&n.stage==Stage::Rest){n.stage=Stage::Reach;n.elapsed=0;}else if(event==Event::Place&&n.stage==Stage::Hold){n.stage=Stage::Transfer;n.elapsed=0;}else if(event!=Event::Tick){++rejected;return false;}
  double left=dt;while(left>1e-12){double d=duration(n.stage);if(!d){n.elapsed+=left;break;}double take=std::min(left,std::max(0.,d-n.elapsed));n.elapsed+=take;left-=take;
   if(n.elapsed>=d-1e-9){if(n.stage==Stage::Secure)n.latched[0]=n.latched[1]=true;if(n.stage==Stage::Release)n.latched[0]=n.latched[1]=false;n.stage=Stage(int(n.stage)+1);n.elapsed=0;}else break;}
  if((n.stage==Stage::Lift||n.stage==Stage::Transfer||n.stage==Stage::Lower)&&(!n.latched[0]||!n.latched[1])){++rejected;return false;}
  teef_char::BodyPose candidate;if(!resolve(n,base,candidate)){++rejected;return false;}n.tick++;state_=n;accepted_=candidate;return true;
 }
};
}

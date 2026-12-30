#pragma once
#include "native-adapter.hpp"
// Functional channel lattice: generic head/trunk/limb sense groups, sampled
// from accepted native rig/ordinary contact state rather than a nerve mesh.
struct SenseAvailability {
 std::array<bool,ri::channelCount> enabled{};std::array<double,ri::channelCount> age{};
 double terrainNoise=0;
 SenseAvailability(){enabled.fill(true);}
};
struct AcceptedSensorSample{
 std::array<V,ri::regionCount> points{};std::array<double,2> flex{},soleLoad{},soleCop{},soleGap{},soleArea{};
 V root{},velocity{};double headRoll=0,headPitch=0,torsoRoll=0,torsoPitch=0,headYaw=0,bodyYaw=0;bool planted[2]{};bool valid=false;
};
inline bool sampleAccepted(const teef_char::BodyPose&p,const teef_human::GroundReport&r,const ri::Sample&s,unsigned who,AcceptedSensorSample&out){
 if(!r.valid)return false;const auto&S=teef_human::population[who].seg;auto put=[&](ri::Region i,V v){out.points[unsigned(i)]=v;};
 put(ri::Region::Head,p.neck+Y*.13f+p.right*p.headSide);put(ri::Region::Trunk,p.chest);
 for(int si=0;si<2;si++){int j=1+si*21,k=S[j].a.x<0?0:1,b=j+3;int ai=k?unsigned(ri::Region::RightShoulder):unsigned(ri::Region::LeftShoulder),li=k?unsigned(ri::Region::RightHip):unsigned(ri::Region::LeftHip);
  for(int a=0;a<3;a++)out.points[ai+a]=p.arms[k][a]; // accepted source-length arm targets
  const V hip=p.legs[k][0],ankle=p.legs[k][2],hint=p.legs[k][1];
  V delta=ankle-hip,axis=delta.normal(),fw=(p.forward-axis*p.forward.dot(axis)).normal(),side=cross(axis,fw).normal();
  if(fw.length()<.8f)return false;
  float upper=(S[b+1].a-S[b].a).length(),lower=(S[b+2].a-S[b+1].a).length();
  V pr=hint-hip-axis*(hint-hip).dot(axis);float lateral=pr.length()>.001f?teef_human::WalkHinge::sideSine*clamp(pr.normal().dot(side),-1.f,1.f):0.f; // same bounded forward direction
  V dir=(fw*sqrtf(1-lateral*lateral)+side*lateral).normal();double d=delta.length(),along=(double(upper)*upper+d*d-double(lower)*lower)/(2*d);
  V knee=hip+axis*float(along)+dir*float(sqrt(std::max(0.,double(upper)*upper-along*along)));
  out.points[li]=hip;out.points[li+1]=knee;out.points[li+2]=ankle;
  out.flex[k]=acos(std::clamp(double((knee-hip).normal().dot((ankle-knee).normal())),-1.,1.));
  out.soleLoad[k]=r.vertical[k];out.soleCop[k]=r.cop[k];out.soleGap[k]=r.minGap[k];out.soleArea[k]=r.area[k];out.planted[k]=s.state.feet[k].planted;
  V sole{};double force=0;for(auto&c:r.cells[k]){double w=r.vertical[k]>1e-9?c.vertical/r.vertical[k]:1./r.cells[k].size();sole=sole+c.world*float(w);force+=w;}
  if(force<.99)return false;put(k?ri::Region::RightSole:ri::Region::LeftSole,sole);
 }
 for(auto v:out.points)if(!std::isfinite(v.x)||!std::isfinite(v.y)||!std::isfinite(v.z))return false;
 out.root=p.root;out.velocity=rv(s.state.velocity);out.headRoll=p.headRoll;out.headPitch=p.headPitch;out.torsoRoll=p.torsoRoll;out.torsoPitch=p.torsoPitch;out.headYaw=p.headYaw;out.bodyYaw=s.state.yaw;out.valid=true;return true;
}
#include "native-balance.hpp"
#include "multi-motor.hpp"
struct CataloguePacket {const char* id;const char* units;ri::Signal signal;};
using CataloguePackets=std::array<CataloguePacket,28>; // 27 shared IDs + explicit observed-vision extension
class SensorWalker{
 ri::Floor floor_;const ri::GroundControl&policy_;ri::Gait gait_;ri::Sample accepted_;
 unsigned who_,style_;const std::function<float(V)>&terrain_;double weight_;ri::SenseFusion fusion_;
 AcceptedSensorSample physical_,previous_;ri::MotorAdvice lastAdvice_{};ri::SensoryFrame lastFrame_{};V predictedVelocity_{};
 double lastDt_=1./60.;bool turning_=false,balancing_=false,observeBalance_=false;ri::TurnBridge turnBridge_;double bodyWeight_=735.,payload_=0;BalanceSample balanceSample_,previousBalance_;BalanceController balanceController_;MultiMotor multi_;
 bool qualify(teef_char::BodyPose base,const ri::Sample&s,AcceptedSensorSample&snap,BalanceSample*balance=nullptr)const{
  for(int l=0;l<3;l++){auto trial=base;teef_human::GroundReport report;if(l)teef_human::fitShoeLod(trial,who_,l);
   if(trial.multiEye&&!teef_human::multiEyes(who_,l).valid)return false;
   if(!teef_human::resolveGround(trial,who_,l,report)||!teef_human::WalkHinge::fit(trial,who_))return false;
   if(l==0){if(!sampleAccepted(trial,report,s,who_,snap))return false;if(balance){*balance=measureBalance(trial,report,snap,who_,bodyWeight_/9.81);if(!balance->valid||balance->gripError>.002)return false;}}
  }return true;
 }
 teef_char::BodyPose makePose(const ri::Sample&s,const ri::MotorAdvice&a,const MultiMotor* candidate=nullptr)const{
  auto p=ordinaryTerrainPose(s,who_,terrain_,weight_,style_,payload_);p.walkingHinge=true;p.headRoll+=float(a.headRoll);p.headPitch+=float(a.headPitch);(candidate?*candidate:multi_).apply(p,who_);return p;
 }
 ri::SensoryFrame observe(ri::Intent intent,const SenseAvailability&avail)const{
  const auto&s=accepted_.state;ri::SensoryFrame f{};f.target=s.steps;f.swing=s.swing>=0;f.settling=s.settling;f.phase=s.phase;f.remaining=f.swing?s.duration*(1-s.phase):0.;
  f.safeSupport=physical_.valid&&((physical_.planted[0]&&physical_.soleLoad[0]>=0)||(physical_.planted[1]&&physical_.soleLoad[1]>=0))&&std::abs(physical_.soleLoad[0]+physical_.soleLoad[1]-weight_)<1e-5;
  f.headRoll=physical_.headRoll;f.headPitch=physical_.headPitch;f.torsoRoll=physical_.torsoRoll;f.torsoPitch=physical_.torsoPitch;
  auto add=[&](ri::SenseChannel c,bool known,double conf,double value,double speed){auto i=unsigned(c);bool seen=known&&avail.enabled[i]&&avail.age[i]<.20;f.channels[i]={seen,seen?ri::unitClamp(conf):0.,avail.age[i],seen?value:0.,seen?speed:0.};};
  // Observation pair expresses one actual contrast over the same forecast sample.
  // An unknown future patch is not silently replaced by zero or by hidden data.
  bool observed=false;double forecast=f.swing&&s.expectation.valid?s.expectation.profile[4]:0.,measured=0;
  if(f.swing&&!f.settling&&s.expectation.valid&&avail.enabled[unsigned(ri::SenseChannel::ObservedTerrain)]&&avail.age[unsigned(ri::SenseChannel::ObservedTerrain)]<.20){
   auto actual=policy_.patch(floor_,s.originalEnd,s.headingEnd);
   if(actual.valid){size_t j=0;for(size_t i=1;i<9;i++)if(std::abs(actual.profile[i]-s.expectation.profile[i])>std::abs(actual.profile[j]-s.expectation.profile[j]))j=i;
    forecast=s.expectation.profile[j];measured=actual.profile[j]+avail.terrainNoise;observed=true;}
  }
  add(ri::SenseChannel::ForecastVision,f.swing&&!f.settling&&s.expectation.valid,.98,forecast,0.);
  add(ri::SenseChannel::ObservedTerrain,observed,.98,measured,0.);
  double hs=(std::abs(physical_.headPitch-previous_.headPitch)+std::abs(physical_.headRoll-previous_.headRoll))/lastDt_;
  double ts=(std::abs(physical_.torsoPitch-previous_.torsoPitch)+std::abs(physical_.torsoRoll-previous_.torsoRoll))/lastDt_;
  add(ri::SenseChannel::HeadOrientation,physical_.valid,1./(1+.07*hs),hypot(physical_.headPitch,physical_.headRoll),hs);
  add(ri::SenseChannel::TorsoOrientation,physical_.valid,1./(1+.07*ts),hypot(physical_.torsoPitch,physical_.torsoRoll),ts);
  double jointConfidence=0,jointVelocity=0;
  for(unsigned j=0;j<ri::regionCount;j++){
   double speed=(physical_.points[j]-previous_.points[j]).length()/lastDt_;
   bool sole=j>=unsigned(ri::Region::LeftSole);
   bool orientation=j<=unsigned(ri::Region::Trunk);
   ri::SenseChannel ch=sole?ri::SenseChannel::PlantarLoadContact:orientation?(j==0?ri::SenseChannel::HeadOrientation:ri::SenseChannel::TorsoOrientation):ri::SenseChannel::JointPoseVelocity;
   auto i=unsigned(ch);
   bool seen=physical_.valid&&avail.enabled[i]&&avail.age[i]<.20;f.regions[j]={seen,seen?ri::unitClamp(1./(1.+.02*speed)):0.,avail.age[i],seen?double(physical_.points[j].y):0.,seen?speed:0.};
   if(!sole&&!orientation){jointConfidence+=f.regions[j].confidence/12.;jointVelocity+=speed/12.;}
  }
  // Actual flexion speed and near-full extension reduce additional requested
  // adjustment capacity. This is artist's feasibility confidence, not human load tolerance.
  double maxFlexRate=0;for(int k=0;k<2;k++)maxFlexRate=std::max(maxFlexRate,std::abs(physical_.flex[k]-previous_.flex[k])/lastDt_);
  jointConfidence*=1./(1.+.035*maxFlexRate);
  add(ri::SenseChannel::JointPoseVelocity,physical_.valid,jointConfidence,.5*(physical_.flex[0]+physical_.flex[1]),jointVelocity);
  double cop=0,contactTrust=0;for(int k=0;k<2;k++)if(physical_.soleLoad[k]>1e-9){
   double share=physical_.soleLoad[k]/weight_;cop+=physical_.soleCop[k]*share;
   contactTrust+=share*ri::unitClamp(.88+.12*std::min(physical_.soleArea[k]/.008,1.))*ri::unitClamp(1.-std::abs(physical_.soleGap[k])/.015);
  }
  add(ri::SenseChannel::PlantarLoadContact,physical_.valid&&f.safeSupport,contactTrust,cop,0.);
  add(ri::SenseChannel::MotorIntent,true,1.,intent.velocity.flat(),0.);
  const double movementResidual=(physical_.velocity-predictedVelocity_).length();
  add(ri::SenseChannel::MotorEfferenceEstimate,physical_.valid,1./(1.+.35*movementResidual),physical_.velocity.length(),movementResidual);
  return f;
 }
public:
 uint64_t rejected=0;
 SensorWalker(unsigned who,unsigned style,ri::Floor floor,const ri::GroundControl&policy,const std::function<float(V)>&terrain,double weight=735.,bool turning=false,bool balance=false,double payload=0.,bool observeBalance=false)
 :floor_(floor),policy_(policy),gait_(ri::profiles.at(who),floor,&policy),who_(who),style_(style),terrain_(terrain),weight_(weight+payload*9.81),turning_(turning),balancing_(balance),observeBalance_(observeBalance||balance||payload>0),bodyWeight_(weight),payload_(payload){
  if(!(payload>=0&&payload<=15&&std::isfinite(payload)))throw std::invalid_argument("ordinary parcel load parameter");gait_.reset();accepted_=gait_.sample();if(turning_&&!teef_human::orientationBankValid())throw std::invalid_argument("source orientation frame correspondence");if(!qualify(makePose(accepted_,{}),accepted_,physical_,observeBalance_?&balanceSample_:nullptr))throw std::invalid_argument("unsupported initial sensory pose");previous_=physical_;previousBalance_=balanceSample_;
 }
 const ri::Sample& sample()const{return accepted_;}
 const ri::MotorAdvice& advice()const{return lastAdvice_;}
 const ri::SensoryFrame& observations()const{return lastFrame_;}
 const AcceptedSensorSample& physical()const{return physical_;}
 const BalanceSample& balancePhysical()const{return balanceSample_;}
 CataloguePackets catalogue()const{
  auto C=[&](ri::SenseChannel c){return lastFrame_.channels[unsigned(c)];};
  auto R=[&](ri::Region r){return lastFrame_.regions[unsigned(r)];};
  auto copy=[&](ri::Signal s,double v,double speed=0.){s.value=s.known?v:0.;s.velocity=s.known?speed:0.;if(!s.known)s.confidence=0;return s;};
  auto arm=[&](int k){auto s=R(k?ri::Region::RightWrist:ri::Region::LeftWrist);return s;};
  auto leg=[&](int k){auto s=C(ri::SenseChannel::JointPoseVelocity);return copy(s,physical_.flex[k],(physical_.flex[k]-previous_.flex[k])/lastDt_);};
  auto foot=[&](int k){auto s=C(ri::SenseChannel::PlantarLoadContact);if(!(physical_.planted[k]&&physical_.soleLoad[k]>1e-8))s.known=false;return copy(s,physical_.soleCop[k],physical_.soleLoad[k]);};
  auto load=[&](int k){return copy(C(ri::SenseChannel::PlantarLoadContact),physical_.soleLoad[k],(physical_.soleLoad[k]-previous_.soleLoad[k])/lastDt_);};
  auto drive=[&](int k){auto q=C(ri::SenseChannel::MotorIntent),eff=C(ri::SenseChannel::MotorEfferenceEstimate);return copy(q,accepted_.state.swing==k?1.:0.,eff.known?eff.velocity:0.);};
  auto armDrive=[&](int k){auto q=C(ri::SenseChannel::MotorIntent);return copy(q,(physical_.points[unsigned(k?ri::Region::RightWrist:ri::Region::LeftWrist)]-physical_.points[unsigned(k?ri::Region::RightShoulder:ri::Region::LeftShoulder)]).dot(rv(ri::rotate({0,0,1},physical_.bodyYaw))));};
  auto unknown=ri::Signal{};
  return {{{"arm.drive.L","forward wrist target metres",armDrive(1)},{"arm.drive.R","forward wrist target metres",armDrive(0)},
   {"arm.pose.L","wrist height metres; speed m/s",arm(1)},{"arm.pose.R","wrist height metres; speed m/s",arm(0)},
   {"cns.phase_and_intent","desired speed m/s; gait phase",copy(C(ri::SenseChannel::MotorIntent),C(ri::SenseChannel::MotorIntent).value,ri::phaseOf(accepted_.state))},
   {"foot.contact.L","COP fraction; vertical N",foot(1)},{"foot.contact.R","COP fraction; vertical N",foot(0)},
   {"hand.contact.L","unobserved",unknown},{"hand.contact.R","unobserved",unknown},{"hand.drive.L","not independently commanded",unknown},{"hand.drive.R","not independently commanded",unknown},{"hand.pose.L","unobserved finger state",unknown},{"hand.pose.R","unobserved finger state",unknown},
   {"jaw.motion","unobserved",unknown},{"jaw.proprio","unobserved",unknown},{"leg.drive.L","swing command flag; motor-copy residual m/s",drive(1)},{"leg.drive.R","swing command flag; motor-copy residual m/s",drive(0)},
   {"leg.load.L","vertical N; rate N/s",load(1)},{"leg.load.R","vertical N; rate N/s",load(0)},{"leg.pose.L","accepted flex radians; rad/s",leg(1)},{"leg.pose.R","accepted flex radians; rad/s",leg(0)},
   {"neck.drive","bounded head-roll command rad",copy(C(ri::SenseChannel::MotorIntent),lastAdvice_.headRoll)},{"neck.proprio","orientation magnitude rad",C(ri::SenseChannel::HeadOrientation)},
   {"trunk.drive","source torso roll command rad",copy(C(ri::SenseChannel::MotorIntent),physical_.torsoRoll)},{"trunk.proprio","orientation magnitude rad",C(ri::SenseChannel::TorsoOrientation)},
   {"vestibular.orientation","head orientation magnitude rad",C(ri::SenseChannel::HeadOrientation)},
   {"vision.terrain","forecast height m at paired sample",C(ri::SenseChannel::ForecastVision)},{"vision.observed_terrain","observed height m at paired sample",C(ri::SenseChannel::ObservedTerrain)}}};
 }
 teef_char::BodyPose pose()const{return makePose(accepted_,lastAdvice_);}
 const MultiMotor& multiState()const{return multi_;}
 const ri::Sample& step(ri::Intent i,double dt,const SenseAvailability&avail=SenseAvailability{},const MultiRequest&request=MultiRequest{}){
  if(!i.velocity.finite()||!std::isfinite(avail.terrainNoise)||std::abs(avail.terrainNoise)>.024)throw std::invalid_argument("sensory input");
  for(auto age:avail.age)if(!std::isfinite(age)||age<0)throw std::invalid_argument("sensory age");
  auto frame=observe(i,avail);auto sense=fusion_;
  auto advice=sense.update(frame,dt,policy_.deadband,policy_.delay);auto next=gait_;auto turnBridge=turnBridge_;ri::TurnAdvice turn;
  if(turning_)turn=turnBridge.propose(accepted_.state,i,dt,std::abs(ri::profiles[who_].leg[1].hip.x-ri::profiles[who_].leg[0].hip.x));
  auto controller=balanceController_;ri::BalanceAdvice balance;
  if(balancing_)balance=controller.propose(balanceSample_,previousBalance_,accepted_,i,dt);
  auto s=next.step(i,dt,&advice,turning_?&turn:nullptr,balancing_?&balance:nullptr);
  auto proposed=multi_;proposed.advance(request,makePose(accepted_,lastAdvice_),accepted_,dt);
  AcceptedSensorSample snap;BalanceSample bs;if(!qualify(makePose(s,advice,&proposed),s,snap,observeBalance_?&bs:nullptr)){++rejected;return accepted_;}
  ri::P desired=ri::limit(i.velocity,1.45),pred=accepted_.state.velocity+ri::limit(desired-accepted_.state.velocity,2.8*dt);
  predictedVelocity_=rv(pred);if(turning_){turnBridge.commit(s.state);turnBridge_=turnBridge;}lastDt_=dt;previous_=physical_;physical_=snap;if(observeBalance_){previousBalance_=balanceSample_;balanceSample_=bs;}if(balancing_)balanceController_=controller;fusion_=sense;gait_=std::move(next);accepted_=s;lastAdvice_=advice;lastFrame_=frame;multi_=proposed;return accepted_;
 }
};

class TurnWalker:public SensorWalker {public:TurnWalker(unsigned who,unsigned style,ri::Floor f,const ri::GroundControl&p,const std::function<float(V)>&q,double weight=735.):SensorWalker(who,style,std::move(f),p,q,weight,true){}};

class BalanceWalker:public SensorWalker {public:BalanceWalker(unsigned who,unsigned style,ri::Floor f,const ri::GroundControl&p,const std::function<float(V)>&q,double payload=0,bool enabled=true):SensorWalker(who,style,std::move(f),p,q,735.,true,enabled,payload,true){}};

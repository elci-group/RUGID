#pragma once
// Functional gameplay signals for ordinary voluntary locomotion.
// No neuronal anatomy, physiological damage, individual nerve targets or
// medical predictions. Explicit simulated-channel semantics and uncertainty.
#include <array>
#include <cmath>
#include <algorithm>
#include <cstdint>
#include <stdexcept>
namespace ri{
enum class SenseChannel:uint8_t {ForecastVision,ObservedTerrain,HeadOrientation,TorsoOrientation,JointPoseVelocity,PlantarLoadContact,MotorIntent,MotorEfferenceEstimate,Count};
enum class Region:uint8_t {Head,Trunk,LeftShoulder,LeftElbow,LeftWrist,RightShoulder,RightElbow,RightWrist,LeftHip,LeftKnee,LeftAnkle,RightHip,RightKnee,RightAnkle,LeftSole,RightSole,Count};
struct Signal{
 bool known=false;double confidence=0,age=0,value=0,velocity=0;
 bool sane()const{return std::isfinite(confidence)&&std::isfinite(age)&&std::isfinite(value)&&std::isfinite(velocity)&&confidence>=0&&confidence<=1&&age>=0;}
 double reliability(double maxAge=.20)const{return known?confidence*std::max(0.,1-age/maxAge):0.;}
};
constexpr unsigned channelCount=unsigned(SenseChannel::Count),regionCount=unsigned(Region::Count);
struct SensoryFrame{
 std::array<Signal,channelCount> channels{};
 std::array<Signal,regionCount> regions{};
 uint64_t target=0;bool swing=false,settling=false,safeSupport=false;
 double remaining=0,phase=0,headRoll=0,headPitch=0,torsoRoll=0,torsoPitch=0;
};
struct MotorAdvice{
 bool known=false,detected=false,ready=false;
 double residual=0,reliability=0,observationTime=0,gain=0,headRoll=0,headPitch=0;
};
inline double unitClamp(double x){return std::clamp(x,0.,1.);}
class SenseFusion {
 uint64_t target_=~uint64_t(0);double evidence_=0,age_=0,time_=0;bool was_=false;
public:
 MotorAdvice update(const SensoryFrame&f,double dt,double deadband=.003,double nominalLag=.155){
  if(!(dt>0&&dt<=.05&&std::isfinite(dt))||!std::isfinite(f.remaining)||f.remaining<0||!std::isfinite(f.phase)||!std::isfinite(f.headRoll)||!std::isfinite(f.headPitch)||!std::isfinite(f.torsoRoll)||!std::isfinite(f.torsoPitch)||!(deadband>=0&&nominalLag>=0))throw std::invalid_argument("sensory frame");
  for(auto s:f.channels)if(!s.sane())throw std::invalid_argument("sensory channel");
  for(auto s:f.regions)if(!s.sane())throw std::invalid_argument("sensory region");
  auto s=[&](SenseChannel c)->const Signal&{return f.channels[unsigned(c)];};
  auto trust=[&](SenseChannel c){return s(c).reliability();};
  if(target_!=f.target||!f.swing||f.settling){target_=f.target;evidence_=age_=time_=0;was_=false;}
  MotorAdvice a{};
  // Forecast/observed pair gives an actionable signed environment contrast.
  // Orientation, joint-state and loaded-contact confidence modulate its
  // importance and remaining movement allowance; they do not invent a target.
  const double visual=std::min(trust(SenseChannel::ForecastVision),trust(SenseChannel::ObservedTerrain));
  const double joint=trust(SenseChannel::JointPoseVelocity),plant=trust(SenseChannel::PlantarLoadContact);
  const double orient=.5*(trust(SenseChannel::HeadOrientation)+trust(SenseChannel::TorsoOrientation));
  const double motor=.5*(trust(SenseChannel::MotorIntent)+trust(SenseChannel::MotorEfferenceEstimate));
  const double swingGate=f.swing&&!f.settling?1.:0.;
  // Support cues receive extra weight in late swing/weight transfer, while
  // forecast has the more useful role before foot contact. Missing != zero.
  double wPlant=.18+.12*unitClamp(f.phase),wJoint=.36-.10*unitClamp(f.phase);
  const double auxiliary=wJoint*joint+wPlant*plant+.16*orient+(.84-wJoint-wPlant)*motor;
  a.reliability=unitClamp(visual*(.20+.80*auxiliary));
  a.known=f.swing&&visual>.15&&f.safeSupport;
  if(a.known){
   const double innovation=std::clamp(s(SenseChannel::ObservedTerrain).value-s(SenseChannel::ForecastVision).value,-.08,.08);
   // Suppress isolated/alternating noise, preserve maintained discrepancies.
   const double alpha=1.-std::exp(-dt/.035);evidence_+=(innovation-evidence_)*alpha;
   a.residual=std::abs(evidence_);const double on=deadband*(1.+.9*(1.-a.reliability)),off=on*.72;
   bool observed=a.residual>(was_?off:on);
   if(observed){if(was_)age_+=dt;else age_=0;was_=true;}else{age_=0;was_=false;}
   a.detected=observed;a.observationTime=age_;
   double delay=nominalLag+.060*(1.-a.reliability);
   a.ready=observed&&age_+1e-9>=delay;
   a.gain=unitClamp((a.reliability-.12)/.88)*swingGate;
  }else{evidence_=0;age_=0;was_=false;}
  // Small independent visual head stabilization from body-frame orientation;
  // an absent/stale orientation measurement suppresses rather than substitutes it.
  const double headTrust=std::min(trust(SenseChannel::HeadOrientation),trust(SenseChannel::TorsoOrientation));
  a.headRoll=std::clamp(-.16*f.torsoRoll-.08*f.headRoll,-.024,.024)*headTrust;
  a.headPitch=std::clamp(-.12*f.torsoPitch-.08*f.headPitch,-.022,.022)*headTrust;
  time_+=dt;return a;
 }
};
}

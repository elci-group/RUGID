#pragma once
#include "gait.hpp"
namespace im {struct P {double x,y,z;};enum Region{foot0,foot1,hip,torso,shoulderAxis,headForward,headUp,upperarm0,upperarm1,forearm0,forearm1,thigh0,thigh1};}
inline V rv(ri::P p){return {float(p.x),float(p.y),float(p.z)};}
inline V pv(im::P p){return {float(p.x),float(p.y),float(p.z)};}
inline V worldLocal(V p,float yaw){return {p.x*cosf(yaw)+p.z*sinf(yaw),p.y,p.z*cosf(yaw)-p.x*sinf(yaw)};}
inline V blendV(V a,V b,float t){return (a*(1-t)+b*t).normal();}
inline teef_char::BodyPose ordinaryPose(const ri::Sample&s,unsigned who,unsigned style=0,double payload=0){
 const auto&S=teef_human::population[who].seg;const auto&st=s.state;teef_char::BodyPose p{};p.root=rv(st.root);p.pelvis={float(st.root.x),float(st.pelvis),float(st.root.z)};p.right={float(cos(st.yaw)),0,float(-sin(st.yaw))};p.forward={float(sin(st.yaw)),0,float(cos(st.yaw))};p.up=Y;
 float h=.5f*(S[4].a.y+S[25].a.y),shoulderY=.5f*(S[1].a.y+S[22].a.y);V origin=p.pelvis-Y*h;
 double leg=.5*(ri::profiles[who].leg[0].upper+ri::profiles[who].leg[0].lower+ri::profiles[who].leg[1].upper+ri::profiles[who].leg[1].lower), mix=ri::clamp((st.velocity.flat()/leg-1.25)/.42,0,1);
 // The last full double-support tick is immediately followed by a swing tick,
 // not an extra zero-phase frame. Close the visual support interval without
 // counting the final tick twice, at the actual caller's fixed timestep.
 const double phase=st.swing>=0?ri::phaseOf(st):(st.next==0?.5:0.)+.10*ri::clamp(st.dual/std::max(.025,.10-st.lastDt),0.,1.);float w=float(st.motionWeight);
 // No authored or captured pose samples: derive ordinary motion from accepted
 // relative feet, current support and instantaneous desired acceleration.
 double foreSpan[2];for(int k=0;k<2;k++)foreSpan[k]=ri::rotate(st.feet[k].p-st.root,-st.yaw).z;
 auto sample=[&](int i,double ph,double m,bool centred=false)->im::P {
  (void)ph;(void)m;(void)centred;
  if(i==im::foot0||i==im::foot1)return {0.,0.,1.};
  if(i==im::hip)return {ri::clamp((ri::rotate((st.feet[0].p+st.feet[1].p)*.5-st.root,-st.yaw)).x*.25,-.020,.020),0.,0.};
  if(i==im::torso)return {0.,0.,0.};
  if(i==im::shoulderAxis)return {0.,0.,ri::clamp((foreSpan[0]-foreSpan[1])*.12,-.10,.10)};
  if(i==im::headForward||i==im::headUp)return {0.,0.,0.};
  int k=(i==im::upperarm1||i==im::forearm1||i==im::thigh1)?1:0;
  double sign=k?1.:-1.,z=ri::clamp(foreSpan[1-k]*.90,-.29,.29);
  if(i==im::upperarm0||i==im::upperarm1)return {sign*.10,-1.,z};
  if(i==im::forearm0||i==im::forearm1)return {sign*.04,-1.,z+.26+.10*std::abs(z)};
  return {0.,-1.,.25};
 };
 p.rollingShoe=true;p.handClose=.18f;p.turningWalk=st.turn.enabled;
 if(st.turn.enabled)for(int k=0;k<2;k++){p.turningEffort[k]=float(st.turn.turnEffort[k]);
  double relative=ri::angle(st.feet[k].heading-st.yaw),bias=st.turn.turnEffort[k]-.5;
  p.thighTwist[k]=float(ri::clamp(.23*relative+.42*bias*std::copysign(1.,st.turn.curvature),-.12,.12));}
 // relaxed non-fist art choice, not captured finger motion
 for(int k=0;k<2;k++){
  auto f=sample(k==0?im::foot0:im::foot1,phase,mix);
  // Rest shoe direction; dynamic support and swing compute roll below.
  auto neutral=sample(k==0?im::foot0:im::foot1,k==0?.23:.73,mix);
  float raw=float(atan2(-f.y,f.z)-atan2(-neutral.y,neutral.z));
  float theta=(raw>.48f?.48f+.26f*tanhf((raw-.48f)/.26f):raw<-.32f?-.32f-.13f*tanhf((-raw-.32f)/.13f):raw)*w;
  if(st.swing==k)theta=float(.10*std::sin(2*ri::pi*st.phase)*std::pow(std::sin(ri::pi*st.phase),2));
  else theta=float(ri::clamp(-foreSpan[k]*.45,-.10,.15))*w;
  if(st.turn.enabled&&st.swing==k){const double fade=std::pow(sin(ri::pi*st.phase),2);theta=clamp(theta+float(.45*(st.turn.travelEffort[k]-.5)*fade),-.45f,.74f);}
  const auto&foot=st.feet[k];const auto&legp=ri::profiles[who].leg[k];
  V n=rv(s.groundNormal[k]),fw={float(sin(foot.heading)),0,float(cos(foot.heading))};fw=(fw-n*n.dot(fw)).normal();
  const auto roll=teef_human::shoeCache().sol[who][k].eval(theta);
  V plane{float(foot.p.x),float(s.groundHeight[k]),float(foot.p.z)};
  float lift=float(std::max(0.,foot.p.y-s.groundHeight[k]-legp.sole));
  p.shoeUp[k]=n;p.shoeForward[k]=fw;p.footPitch[k]=theta;
  p.legs[k][2]=plane+n*(roll.height+lift)+fw*roll.advance;
  p.soleFloor[k]=plane.y;
 }
 // Transfer the actual bilateral foot-centre lateral displacement (bounded).
 // Then solve the common vertical reach interval against the new physical shoe origins.
 float lateral=clamp(float(sample(im::hip,phase,mix,true).x*leg),-.035f,.035f)*w;
 V shift=p.right*lateral;
 if(st.balance.enabled)shift=shift+p.right*float(st.balance.pelvisSide)+p.forward*float(st.balance.pelvisForward);
 p.pelvis=p.pelvis+shift;float ceiling=1e7f;
 for(int k=0;k<2;k++){auto &l=ri::profiles[who].leg[k];V hip=rv(s.hips[k])+shift;
  V d=hip-p.legs[k][2];float r=float(l.upper+l.lower-.00151);
  float dz=sqrtf(max(.000001f,r*r-d.x*d.x-d.z*d.z));
  ceiling=std::min(ceiling,p.legs[k][2].y+dz-(hip.y-p.pelvis.y));}
 p.pelvis.y=std::min(p.pelvis.y,ceiling);origin=p.pelvis-Y*h;
 V tor=pv(sample(im::torso,phase,mix,true)),ss=pv(sample(im::shoulderAxis,phase,mix,true)),hf=pv(sample(im::headForward,phase,mix,true)),hu=pv(sample(im::headUp,phase,mix,true));
 p.naturalWalk=true;p.fullIntimation=true;p.torsoYaw=-ss.z*w;p.torsoPitch=tor.z*w;p.torsoRoll=-tor.x*w;
 p.headYaw=hf.x*w;p.headPitch=-hf.y*w;p.headRoll=-hu.x*w;p.headPivotY=shoulderY+.075f;
 // Actual accepted foot offsets induce shoulder counter-rotation. Trunk/head yaw is a
 // bounded difference from the accepted world pelvis heading, applied once.
 if(st.turn.enabled){
  p.torsoYaw+=float(ri::clamp(ri::angle(st.turn.trunk-st.yaw),-.18,.18));
  p.headYaw+=float(ri::clamp(ri::angle(st.turn.head-st.yaw),-.32,.32));
  p.torsoRoll+=float(ri::clamp(st.turn.roll,-.13,.13));
 }
if(st.balance.enabled){p.torsoPitch+=float(st.balance.leanPitch);p.torsoRoll+=float(st.balance.leanRoll);p.headPitch-=float(.38*st.balance.leanPitch);p.headRoll-=float(.38*st.balance.leanRoll);p.headSide=float(ri::clamp(.32*st.balance.pelvisSide-.022*st.balance.leanRoll,-.012,.012));}
 auto tq=teef_human::Quat::spin(Y,p.torsoYaw).then(teef_human::Quat::spin(V{1,0,0},p.torsoPitch)).then(teef_human::Quat::spin(V{0,0,1},p.torsoRoll));
 auto toWorld=[&](V v){return origin+worldLocal(v,float(st.yaw));};
 auto upper=[&](V v){return Y*h+tq.apply(v-Y*h);};
 p.chest=toWorld(upper(Y*(h+.30f)));p.neck=toWorld(upper(Y*p.headPivotY));p.exposure=1;p.detail=1;
 p.payloadMass=float(payload);
 if(payload>0){
  V shoulderMid=(toWorld(upper(S[1].a))+toWorld(upper(S[22].a)))*.5f;
  float reach=1e6f;for(int j:{1,22})reach=std::min(reach,(S[j+1].a-S[j].a).length()+(S[j+2].a-S[j+1].a).length());
  float scale=clamp((reach-.025f)/.53f,.72f,1.f);
  // One shared parcel and two fixed relative handles. Small bodies hold it
  // closer using original source reach; no individual handle relocation.
  p.carryCentre=shoulderMid+p.forward*(.29f*scale)-Y*(.20f*scale);p.handClose=.40f;
  for(int k=0;k<2;k++)p.carryHandle[k]=p.carryCentre+p.right*((k==0?-1.f:1.f)*p.carryHalf.x)-Y*.065f-p.forward*.025f;
 }
 for(int si=0;si<2;si++){int j=1+si*21,k=S[j].a.x<0?0:1;int sign=k==0?-1:1;
  V shoulder=toWorld(upper(S[j].a));float u=(S[j+1].a-S[j].a).length(),l=(S[j+2].a-S[j+1].a).length();
  auto upperArm=blendV({sign*.11f,-1,0},pv(sample(k==0?im::upperarm0:im::upperarm1,phase,mix)),w);
  auto foreArm=blendV({sign*.04f,-1,.12f},pv(sample(k==0?im::forearm0:im::forearm1,phase,mix)),w);
  if(st.turn.enabled){
   // Small complementary shoulder/forearm stride amplitude modulation from
   // opposite-leg travel effort. Original segment dimensions remain fixed.
   float scale=float(1.+.42*(st.turn.travelEffort[1-k]-.5));upperArm.z*=scale;foreArm.z*=scale;upperArm=upperArm.normal();foreArm=foreArm.normal();
  }
  p.arms[k][0]=shoulder;p.arms[k][1]=shoulder+worldLocal(upperArm,float(st.yaw))*u;p.arms[k][2]=p.arms[k][1]+worldLocal(foreArm,float(st.yaw))*l;
  if(payload>0){V end=p.carryHandle[k],hint=shoulder-Y*.30f+p.forward*.10f+p.right*(sign*.105f);
   p.arms[k][1]=teef_human::ik(shoulder,end,hint,u,l);p.arms[k][2]=end;}
  p.legs[k][0]=rv(s.hips[k])+(p.pelvis-V{float(st.root.x),float(st.pelvis),float(st.root.z)});const auto&legp=ri::profiles[who].leg[k];
  V thigh=pv(sample(k==0?im::thigh0:im::thigh1,phase,mix));
  if(st.turn.enabled){ // ordinary generalized hip steering effort influences lateral hint, not axial ankle spin
   float side=k==0?-1.f:1.f;thigh.x+=side*float(.30*(st.turn.turnEffort[k]-.5));thigh.z*=float(st.turn.travel[k]);thigh=thigh.normal();
  }
  p.legs[k][1]=p.legs[k][0]+worldLocal(blendV({0,-1,.25f},thigh,w),float(st.yaw))*float(legp.upper);
 }
 return p;
}


// New explicit terrain path. Prior ordinaryPose remains untouched and exact.
// Bodyweight is supplied by the game caller; 735 N default in fixture is decorative.
inline teef_char::BodyPose ordinaryTerrainPose(const ri::Sample&s,unsigned who,const std::function<float(V)>&terrain,double weight,unsigned style=0,double payload=0){
 auto p=ordinaryPose(s,who,style,payload);const auto&st=s.state;p.floorQuery=&terrain;p.bodyWeight=weight;
 double share[2]{.5,.5};
 if(st.swing>=0){share[st.swing]=0;share[1-st.swing]=1;}
 else if(st.preparing){double w=ri::smooth(st.startTransfer/.10);share[st.next]=.5*(1-w);share[1-st.next]=1-share[st.next];}
 else if(st.steps>0){double w=ri::smooth(st.dual/.10);double move=st.motionWeight;int k=1-st.next;
  share[k]=.5+(w-.5)*move;share[1-k]=1-share[k];}
 const double phase=ri::phaseOf(st);
 // Analytic relative stance envelope: do not turn this into an absolute
 // dynamic GRF without mass acceleration. Reweight only when both feet
 // carry load; normalize to the caller's total bodyweight.
 if(st.swing<0&&!st.preparing&&st.steps>0){double sum=0;
  for(int k=0;k<2;k++){double t=phase-.5*k;t-=floor(t);
   share[k]*=1+st.motionWeight*(1.+.15*std::cos(2*ri::pi*t)-1);sum+=share[k];}
  for(auto&w:share)w/=sum;}
 if(st.turn.enabled&&st.swing<0){ // retain relative stance envelope, add bounded relative steering intent
  double sum=0;for(int k=0;k<2;k++){share[k]*=1.+.45*(st.turn.turnEffort[k]-.5);sum+=share[k];}if(sum>1e-12)for(auto &q:share)q/=sum;
 }
 if(st.balance.enabled&&st.balance.known&&st.swing<0&&!st.preparing){
  // Existing relative vertical stance profile remains primary. Redistribute
  // a bounded fraction of the current double-support bodyweight toward the
  // projected COM-informed support request; no fictitious swing-foot load.
  auto a=st.feet[0].p,b=st.feet[1].p,d=b-a;d.y=0;ri::P q{st.balance.supportX,0,st.balance.supportZ};a.y=0;
  double target=d.dot(d)>1e-8?ri::clamp((q-a).dot(d)/d.dot(d),0.,1.):.5;
  double delta=ri::clamp(target-share[1],-.15,.15)*(.40*4*share[0]*share[1]);
  share[1]+=delta;share[0]-=delta;
 }
 share[0]=ri::clamp(share[0],0,1);share[1]=1-share[0];
 for(int k=0;k<2;k++){
  p.supportShare[k]=share[k];p.soleLift[k]=float(std::max(0.,st.feet[k].p.y-s.groundHeight[k]-ri::profiles[who].leg[k].sole));
  double t=phase-.5*k;t-=floor(t);p.copTarget[k]=float(.5+(.08+.84*ri::smooth(ri::clamp(t/.6,0.,1.))-.5)*st.motionWeight);
  if(st.balance.enabled&&st.balance.known&&st.feet[k].planted){ri::P f=st.feet[k].p;double off=(st.balance.supportX-f.x)*sin(st.feet[k].heading)+(st.balance.supportZ-f.z)*cos(st.feet[k].heading);
   p.copTarget[k]=clamp(p.copTarget[k]+float(ri::clamp(off*.20,-.04,.04)),.02f,.98f);}

 }return p;
}


// Transactional native entrypoint for the new controller. Reject unsupported
// pose candidates before committing the simulated state. Does not affect 0.5.
class GroundWalker{
 ri::Gait gait_;ri::Sample accepted_;unsigned who_,style_;const std::function<float(V)>&terrain_;double weight_;bool hinge_;
public:
 uint64_t rejected=0;unsigned lastError=0,lastLOD=0;
 GroundWalker(unsigned who,unsigned style,ri::Floor floor,const ri::GroundControl&policy,const std::function<float(V)>&terrain,double weight=735.,bool hinge=true):
 gait_(ri::profiles[who],floor,&policy),who_(who),style_(style),terrain_(terrain),weight_(weight),hinge_(hinge){gait_.reset();accepted_=gait_.sample();}
 const ri::Sample& sample()const{return accepted_;}
 teef_char::BodyPose pose()const{auto p=ordinaryTerrainPose(accepted_,who_,terrain_,weight_,style_);p.walkingHinge=hinge_;return p;}
 const ri::Sample& step(ri::Intent i,double dt){auto next=gait_;auto s=next.step(i,dt);
   auto p=ordinaryTerrainPose(s,who_,terrain_,weight_,style_);p.walkingHinge=hinge_;
   for(int l=0;l<3;l++){auto trial=p;teef_human::GroundReport rep;if(l)teef_human::fitShoeLod(trial,who_,l);if(!teef_human::resolveGround(trial,who_,l,rep)){++rejected;lastError=rep.invalid;lastLOD=l;return accepted_;}if(hinge_&&!teef_human::WalkHinge::fit(trial,who_)){++rejected;lastError=9;lastLOD=l;return accepted_;}}
   gait_=std::move(next);accepted_=s;return accepted_;
 }
};

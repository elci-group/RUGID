#pragma once
// Independent benign motor channels. No body pose playback.
struct MultiRequest{
 bool enabled=false;double arm[2]{},curl[2]{};int epoch=0,inspectSide=0;
 bool gazeKnown=false,inspectWrist=false,gesture=false;V gazeWorld{};
};
struct MultiMotor{
 bool enabled=false;
 double arm[2]{},curl[2]{.18,.18},neckYaw=0,neckPitch=0,ocularYaw=0,ocularPitch=0,posture=0;
 double allowance=1,vergence=0,gazeError=0;int inspectTicks=0,gestureTicks=0,epoch=0,inspectSide=0,completedInspection=0,completedGesture=0;
 static double chase(double a,double b,double speed,double dt){return a+std::clamp(b-a,-speed*dt,speed*dt);}
 void advance(const MultiRequest&r,const teef_char::BodyPose&p,const ri::Sample&s,double dt){
  if(!r.enabled&&!enabled)return;
  for(int k=0;k<2;k++)if(!std::isfinite(r.arm[k])||r.arm[k]<0||r.arm[k]>1||!std::isfinite(r.curl[k])||r.curl[k]<0||r.curl[k]>1)throw std::invalid_argument("multi motor intent");
  if(r.gazeKnown&&(!std::isfinite(r.gazeWorld.x)||!std::isfinite(r.gazeWorld.y)||!std::isfinite(r.gazeWorld.z)))throw std::invalid_argument("gaze target");
  if(r.enabled&&(r.epoch<epoch||r.inspectSide<0||r.inspectSide>1))throw std::invalid_argument("task epoch");
  if(r.enabled&&r.epoch!=epoch){epoch=r.epoch;inspectSide=r.inspectSide;inspectTicks=gestureTicks=0;}
  enabled=true;double capture=s.state.balance.known?s.state.balance.captureError:0; // accepted balance, not future data
  double desiredAllowance=std::clamp(1.-std::max(0.,capture-.09)*3.,.25,1.);
  allowance=chase(allowance,desiredAllowance,2.5,dt);
  for(int k=0;k<2;k++){arm[k]=chase(arm[k],r.enabled?r.arm[k]*allowance:0.,1.7,dt);curl[k]=chase(curl[k],r.enabled?r.curl[k]:.18,2.0,dt);}
  posture=chase(posture,.055*(arm[1]-arm[0]),.30,dt);
  double yaw=0,pitch=0,dist=3.;
  if(r.enabled&&r.gazeKnown){V d=r.gazeWorld-(p.neck+Y*.14f);dist=d.length();yaw=atan2(d.dot(p.right),d.dot(p.forward))-(p.headYaw-neckYaw);pitch=atan2(-d.dot(Y),std::hypot(d.dot(p.right),d.dot(p.forward)))-(p.headPitch-neckPitch);}
  double rawYaw=yaw,rawPitch=pitch; yaw=std::clamp(yaw,-.78,.78);pitch=std::clamp(pitch,-.32,.65);
  neckYaw=chase(neckYaw,std::clamp(yaw*.68,-.50,.50),1.3,dt);
  neckPitch=chase(neckPitch,std::clamp(pitch*.60,-.22,.34),1.1,dt);
  ocularYaw=chase(ocularYaw,std::clamp(yaw-neckYaw,-.34,.34),5.1,dt);
  ocularPitch=chase(ocularPitch,std::clamp(pitch-neckPitch,-.27,.27),4.5,dt);
  vergence=chase(vergence,r.gazeKnown?std::clamp(atan2(.03,std::max(.25,dist)),0.,.12):0.,2.,dt);
  gazeError=std::hypot(rawYaw-neckYaw-ocularYaw,rawPitch-neckPitch-ocularPitch);
  if(r.inspectWrist&&r.gazeKnown&&arm[inspectSide]>.83&&gazeError<.17&&inspectTicks<18){if(++inspectTicks==18)completedInspection++;}
  int other=1-inspectSide;if(r.gesture&&arm[other]>.70&&curl[other]>.65&&gestureTicks<30){if(++gestureTicks==30)completedGesture++;}
 }
 void apply(teef_char::BodyPose&p,unsigned who)const{
  if(!enabled)return;
  p.multiMotor=true;p.multiEye=true;
  const auto&S=teef_human::population[who].seg;float hip=.5f*(S[4].a.y+S[25].a.y);
  auto world=[&](V v){return p.right*v.x+p.up*v.y+p.forward*v.z;};
  V origin=p.pelvis-p.up*hip;
  auto tq=teef_human::Quat::spin(Y,p.torsoYaw).then(teef_human::Quat::spin({1,0,0},p.torsoPitch)).then(teef_human::Quat::spin({0,0,1},p.torsoRoll+float(posture)));
  p.torsoRoll+=float(posture);
  auto u=[&](V v){return origin+world(Y*hip+tq.apply(v-Y*hip));};
  p.chest=u(Y*(hip+.30f));p.neck=u(Y*p.headPivotY);
  p.headYaw+=float(neckYaw);p.headPitch+=float(neckPitch);
  for(int k=0;k<2;k++){
   p.multiCurl[k]=float(curl[k]);p.eyeYaw[k]=float(std::clamp(ocularYaw+(k?-vergence:vergence),-.39,.39));p.eyePitch[k]=float(ocularPitch);
   int j=S[1].a.x<0?1+21*k:22-21*k;float sign=k?1.f:-1.f;
   V sh=u(S[j].a);float ul=(S[j+1].a-S[j].a).length(),ll=(S[j+2].a-S[j+1].a).length();
   // Source-relative shoulder, existing neutral swing and independently driven presentation/reach target.
   V neutral=p.arms[k][2]-p.arms[k][0],hint=p.arms[k][1]-p.arms[k][0];
   bool inspecting=k==inspectSide;V goal=p.right*(sign*(inspecting?.06f:.15f))+p.forward*(inspecting?.38f:.32f)+p.up*(inspecting?.035f:-.18f);
   V v=lerp(neutral,goal,float(arm[k]));float d=std::clamp(v.length(),fabsf(ul-ll)+.018f,ul+ll-.006f);
   V e=sh+v.normal()*d;V pole=lerp(hint,p.right*(sign*.16f)-p.up*.30f,float(arm[k]));
   p.arms[k][0]=sh;p.arms[k][1]=teef_human::ik(sh,e,sh+pole,ul,ll);p.arms[k][2]=e;
  }
 }
};

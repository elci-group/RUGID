#pragma once
#include "gait.hpp"
inline V rv(ri::P p){return {float(p.x),float(p.y),float(p.z)};}
inline V pv(pe::P p){return {float(p.x),float(p.y),float(p.z)};}
inline V worldLocal(V p,float yaw){return {p.x*cosf(yaw)+p.z*sinf(yaw),p.y,p.z*cosf(yaw)-p.x*sinf(yaw)};}
inline V blendV(V a,V b,float t){return (a*(1-t)+b*t).normal();}
inline teef_char::BodyPose ordinaryPose(const ri::Sample&s,unsigned who){
 const auto&S=teef_human::population[who].seg;const auto&st=s.state;teef_char::BodyPose p{};p.root=rv(st.root);p.pelvis={float(st.root.x),float(st.pelvis),float(st.root.z)};p.right={float(cos(st.yaw)),0,float(-sin(st.yaw))};p.forward={float(sin(st.yaw)),0,float(cos(st.yaw))};p.up=Y;
 float h=.5f*(S[4].a.y+S[25].a.y),shoulderY=.5f*(S[1].a.y+S[22].a.y);V origin=p.pelvis-Y*h;
 double leg=.5*(ri::profiles[who].leg[0].upper+ri::profiles[who].leg[0].lower+ri::profiles[who].leg[1].upper+ri::profiles[who].leg[1].lower), mix=ri::clamp((st.velocity.flat()/leg-1.25)/.42,0,1);
 const double phase=ri::phaseOf(st);float w=float(st.motionWeight);
 V tor=pv(pe::sample(pe::torso,phase,mix,true)),ss=pv(pe::sample(pe::shoulderAxis,phase,mix,true)),hf=pv(pe::sample(pe::headForward,phase,mix,true)),hu=pv(pe::sample(pe::headUp,phase,mix,true));
 p.naturalWalk=true;p.torsoYaw=-ss.z*w;p.torsoPitch=tor.z*w;p.torsoRoll=-tor.x*w;
 p.headYaw=hf.x*w;p.headPitch=-hf.y*w;p.headRoll=-hu.x*w;p.headPivotY=shoulderY+.075f;
 auto tq=teef_human::Quat::spin(Y,p.torsoYaw).then(teef_human::Quat::spin(V{1,0,0},p.torsoPitch)).then(teef_human::Quat::spin(V{0,0,1},p.torsoRoll));
 auto toWorld=[&](V v){return origin+worldLocal(v,float(st.yaw));};
 auto upper=[&](V v){return Y*h+tq.apply(v-Y*h);};
 p.chest=toWorld(upper(Y*(h+.30f)));p.neck=toWorld(upper(Y*p.headPivotY));p.exposure=1;p.detail=1;
 for(int si=0;si<2;si++){int j=1+si*21,k=S[j].a.x<0?0:1;int sign=k==0?-1:1;
  V shoulder=toWorld(upper(S[j].a));float u=(S[j+1].a-S[j].a).length(),l=(S[j+2].a-S[j+1].a).length();
  auto upperArm=blendV({sign*.11f,-1,0},pv(pe::sample(k==0?pe::upperarm0:pe::upperarm1,phase,mix)),w);
  auto foreArm=blendV({sign*.04f,-1,.12f},pv(pe::sample(k==0?pe::forearm0:pe::forearm1,phase,mix)),w);
  p.arms[k][0]=shoulder;p.arms[k][1]=shoulder+worldLocal(upperArm,float(st.yaw))*u;p.arms[k][2]=p.arms[k][1]+worldLocal(foreArm,float(st.yaw))*l;
  p.legs[k][0]=rv(s.hips[k]);const auto&legp=ri::profiles[who].leg[k];
  V thigh=pv(pe::sample(k==0?pe::thigh0:pe::thigh1,phase,mix));
  p.legs[k][1]=p.legs[k][0]+worldLocal(blendV({0,-1,.25f},thigh,w),float(st.yaw))*float(legp.upper);p.legs[k][2]=rv(st.feet[k].p);
  if(st.swing==k){V f=pv(pe::sample(k==0?pe::foot0:pe::foot1,phase,mix));float ref=-atan2f(f.y,f.z);V rest=S[j+5].b-S[j+5].a;float restAngle=-atan2f(rest.y,rest.z);p.footPitch[k]=clamp(ref-restAngle,-.33f,.33f)*float(pow(sin(ri::pi*st.phase),2))*w;}
  p.soleFloor[k]=float(st.root.y); // native guard is flat-floor presentation; terrain callers supply sampled floor.
 }
 return p;
}

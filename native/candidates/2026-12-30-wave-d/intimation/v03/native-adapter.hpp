#pragma once
// Neutral presentation adapter. No combat, damage, weapon, or injury behavior.
#include "gait.hpp"
inline V rv(ri::P p){return {float(p.x),float(p.y),float(p.z)};}
inline V worldLocal(V p,float yaw){return {p.x*cosf(yaw)+p.z*sinf(yaw),p.y,p.z*cosf(yaw)-p.x*sinf(yaw)};}
inline teef_char::BodyPose ordinaryPose(const ri::Sample&s,unsigned who){
 const auto&S=teef_human::population[who].seg;const auto&st=s.state;teef_char::BodyPose p{};p.root=rv(st.root);p.pelvis={float(st.root.x),float(st.pelvis),float(st.root.z)};p.right={float(cos(st.yaw)),0,float(-sin(st.yaw))};p.forward={float(sin(st.yaw)),0,float(cos(st.yaw))};p.up=Y;
 float h=.5f*(S[4].a.y+S[25].a.y);V origin=p.pelvis-Y*h;
 p.chest=origin+Y*(h+.30f);p.neck=origin+Y*(h+.45f);p.exposure=1;p.detail=1;
 for(int si=0;si<2;si++){int j=1+si*21,k=S[j].a.x<0?0:1;int sign=k==0?-1:1;
  V shoulder=origin+worldLocal(S[j].a,float(st.yaw));float u=(S[j+1].a-S[j].a).length(),l=(S[j+2].a-S[j+1].a).length();
  // Modest ordinary arm counter-swing from accepted leg phase; style fixture, not mocap.
  float amp=float(ri::clamp(st.velocity.flat()/1.45,0,1));float cyc=st.swing<0?0.f:float(sin(2*ri::pi*st.phase))*(st.swing==k?-1:1);
  p.arms[k][0]=shoulder;p.arms[k][1]=shoulder+(p.right*(sign*.12f)-Y*.97f+p.forward*(.09f+.22f*cyc*amp)).normal()*u;p.arms[k][2]=p.arms[k][1]+(p.right*(sign*.05f)-Y*.95f+p.forward*(.30f+.26f*cyc*amp)).normal()*l;
  p.legs[k][0]=rv(s.hips[k]);p.legs[k][1]=p.legs[k][0]-Y*.29f+p.forward*.18f;p.legs[k][2]=rv(st.feet[k].p);
 }
 return p;
}
inline V exactSolvedAnkle(const teef_char::BodyPose&p,unsigned who,int side){
 const auto&S=teef_human::population[who].seg;V r=p.right.normal(),up=p.up.normal(),fw=p.forward.normal();r=(r-up*up.dot(r)).normal();fw=(fw-r*r.dot(fw)-up*up.dot(fw)).normal();float hy=.5f*(S[4].a.y+S[25].a.y);V origin=p.pelvis-up*hy;
 for(int si=0;si<2;si++){int j=1+si*21;if((S[j].a.x<0?0:1)!=side)continue;int b=j+3;V q=p.legs[side][2]-origin,end{q.dot(r),q.dot(up),q.dot(fw)};V a=S[b].a,k=S[b+1].a,foot=S[b+2].a;V d=p.legs[side][1]-p.legs[side][0],hint=a+V{d.dot(r),d.dot(up),d.dot(fw)};(void)teef_human::ik(a,end,hint,(k-a).length(),(foot-k).length());return origin+r*end.x+up*end.y+fw*end.z;}
 return p.legs[side][2];
}

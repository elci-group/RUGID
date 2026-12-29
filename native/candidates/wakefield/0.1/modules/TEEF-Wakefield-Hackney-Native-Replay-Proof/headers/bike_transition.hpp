#pragma once
// Presentation-only Teef parked-bike mount/dismount catalogue.
// Include after park.hpp. No physics modification, allocation or I/O here.
namespace teef_bike_transition {
constexpr int perDirection=50;
struct State{
 bool active=false,mount=false;
 int index=0;
 float elapsed=0,duration=0,yaw=0;
 static constexpr float seconds[5]={.86f,1.03f,1.24f,1.53f,1.83f};
 void start(bool mounting,int styleIndex,float angle){
    mount=mounting;index=(styleIndex%perDirection+perDirection)%perDirection;yaw=angle;
    elapsed=0;duration=seconds[(index/2)%5]+(index/10)*.043f+(!mounting?.14f:0.f);
    active=true;
 }
 bool step(float dt){
    if(!active||!(dt>0))return false;
    elapsed=min(duration,elapsed+dt);
    if(elapsed<duration)return false;
    active=false;return true;
 }
 float progress() const{return duration>0?clamp(elapsed/duration):0.f;}
 int side()const{return (index&1)?1:-1;}
 int family()const{return index/10;}
 int pacing()const{return (index/2)%5;}
};
struct KeyPose{
 V root{},pelvis{},chest{},neck{},forward{},right{},up{};
 V arms[2][3]{},legs[2][3]{};
 float contact[2]{},planted[2]{};
 V grip[2]{},gripAxis{},gripForward{},gripUp{};
 float gripRadius=.019f,gripHalfSpan=.428f;
};
struct Profile{
 float pelvisOut,rearArc,arcLift,bias,turn,approach;
};
constexpr Profile authored[]={
  {.649f,.726f,.095f,.050f,.37f,.06f}, // standard swing
  {.573f,.585f,.140f,.123f,.46f,.02f}, // compact, higher knee
  {.699f,.791f,.112f,-.018f,.62f,.12f}, // rear clearance
  {.621f,.661f,.208f,.083f,.53f,.09f}, // peg-assisted
  {.681f,.757f,.159f,-.045f,.76f,.17f}, // side approach and turn
};
inline float ease(float x){x=clamp(x);return x*x*(3-2*x);}
inline float phase(float x,float a,float b){return ease((x-a)/max(.0001f,b-a));}
inline V mixV(V a,V b,float u){return a+(b-a)*u;}
inline V anchor(const Bike&bike,V local,int group){return posed(bike,local,group,bike.clock,false,false);}
// Authored bike-only.dat group 3, material 1, bar centre (y=1.060,z=.419), radius .019.
 // City has its independent rendered pole (y=1.073,z=.369), radius .018.
 inline V gripLocal(const Bike& b,int i,bool cop=false){
    const bool city=!cop&&b.vehicle==teef_riding::Vehicle::City;
    return {(i?1.f:-1.f)*.348f,city?1.073f:1.060f,city?.369f:.419f};
 }
 inline void gripFrame(const Bike&b,KeyPose&q,bool cop=false){
   bool city=!cop&&b.vehicle==teef_riding::Vehicle::City;q.gripRadius=city?.018f:.019f;q.gripHalfSpan=city?.348f:.428f;
   for(int i=0;i<2;i++)q.grip[i]=anchor(b,gripLocal(b,i,cop),3);
   q.gripAxis=(q.grip[1]-q.grip[0]).normal();
   auto c=gripLocal(b,0,cop);
   V u=anchor(b,c+Y*.1f,3)-q.grip[0];q.gripUp=(u-q.gripAxis*u.dot(q.gripAxis)).normal();
   V ff=anchor(b,c+V{0,0,.1f},3)-q.grip[0];q.gripForward=(ff-q.gripAxis*ff.dot(q.gripAxis)-q.gripUp*ff.dot(q.gripUp)).normal();
 }
 inline V mountSpace(const Bike&bike,const State&s,V p){
 return bike.p+dir(s.yaw).side()*p.x+Y*p.y+dir(s.yaw)*p.z;
}
inline float lengthXY(V p){return sqrtf(p.x*p.x+p.z*p.z);}
inline V softJoint(V origin,V& end,V hint,float a,float b,bool fixed){
 const V q=end-origin;
 const float raw=q.length(),bound=a+b-.007f;
 V axis=raw>1.e-4f?q/raw:V{0,0,1};
 float d=clamp(raw,fabsf(a-b)+.009f,bound);
 if(!fixed&&raw>bound)end=origin+axis*d;
 if(fixed&&raw>bound){
    // Extreme terrain can exceed authored limb reach. Keep checked
    // contact continuous; a balanced knee still lies on the link.
    return mixV(origin,end,a/(a+b));
 }
 V direction=hint-origin;direction=direction-axis*axis.dot(direction);
 if(direction.length()<.021f)direction=cross(axis,fabsf(axis.y)>.77f?V{1,0,0}:Y);
 direction=direction.normal();
 const float dist=(d*d+a*a-b*b)/(2*d);
 return origin+axis*dist+direction*sqrtf(max(0.f,a*a-dist*dist));
}
inline V floorAnkle(const Park&w,const Bike&bike,const State&s,V p){
 V world=mountSpace(bike,s,p);
 world.y=w.floor(world)+.108f;
 return world;
}
inline V dismountStop(const Park&w,const Bike&bike,const State&s){
 const auto d=authored[s.family()];
 V q=mountSpace(bike,s,{s.side()*(d.pelvisOut+.007f*s.pacing()),0,-.20f-d.approach*.24f});
 q.y=w.floor(q);
 return q;
}
inline KeyPose poseAt(const Park&w,const Bike&bike,const State&s,float t){
 const float side=float(s.side()), speed=float(s.pacing())/4;
 const int near=s.side()<0?0:1,far=1-near;
 const auto d=authored[s.family()];
 const float width=d.pelvisOut+.007f*s.pacing();
 const float slow=(speed-.5f)*.08f;
 const float timing=s.mount?clamp(t):1-clamp(t);
 const float leave=(!s.mount?.02f:0.f);
 const float drift=(!s.mount?.017f:0.f);
 // Both directions share compatible mounted and standing endpoints.
 // Dismount places the lead foot first and uses a slightly lower arc
 // after the saddle to spread deceleration over the free leg.
 const float pelvisMove=phase(timing,.296f+slow+leave,.828f+slow);
 const float arc=phase(timing,.215f+slow+drift,.811f+slow+drift);
 const float hipF=sin(pi*phase(timing,.21f+slow,.87f+slow));
 const float chestDip=sin(pi*phase(timing,.06f+slow,.55f+slow));
 const float axisYaw=(1-phase(timing,.17f,.78f))*side*d.turn+side*.11f*hipF;
 const V axis=dir(s.yaw+axisYaw),R=axis.side();
 KeyPose out{};gripFrame(bike,out);
 const V stable=mountSpace(bike,s,{side*width,.916f,-.20f-d.approach*.24f});
 const V seated=anchor(bike,{0,.921f,-.176f},4);
 const float lift=d.arcLift*(s.mount?1.0f:.82f);
 const float nearPeel=.475f+slow-(d.arcLift>.17f?.125f:0);
 const float farPeel=.17f+slow+drift;
 const V lockNear=floorAnkle(w,bike,s,{side*(width+.105f),0,-.016f-d.approach*.30f});
 const V lockFar=floorAnkle(w,bike,s,{side*(width-.102f),0,-.397f-d.approach*.30f});
 out.pelvis=mixV(stable,seated,pelvisMove)+Y*(hipF*(.050f+lift*.46f));
 float capY=out.pelvis.y;
 // Keep the support leg within neutral reach until the exact contact
 // breaks. Soften the gate through the initial heel lift to avoid a pop.
 for(int j=0;j<2;j++){
    const bool close=j==near;
    const float blend=1-phase(timing,close?nearPeel:farPeel,(close?nearPeel:farPeel)+.13f);
    const float sign=j==0?-1.f:1.f;
    const V boot=close?lockNear:lockFar;
    const V bearing=out.pelvis+R*(sign*.10f)-boot;
    const float dy=sqrtf(max(.04f,sq(.828f)-sq(bearing.span())));
    capY=min(capY,mix(out.pelvis.y,min(out.pelvis.y,boot.y+dy+.014f),blend));
 }
 const float compression=max(0.f,out.pelvis.y-capY);
 out.pelvis.y=capY;
 out.root=out.pelvis;out.root.y=w.floor(out.root);
 const V standingChest=stable+Y*.426f+axis*.025f;
 const V rideChest=anchor(bike,{0,1.332f,.022f},4);
 const V standingNeck=stable+Y*.575f+axis*.048f;
 const V rideNeck=anchor(bike,{0,1.455f,.041f},4);
 const float reach=phase(timing,.12f+slow,.75f+slow);
 out.chest=mixV(standingChest,rideChest,pelvisMove)+axis*(.091f*chestDip+.041f*hipF)
               +R*(-side*.071f*chestDip)+Y*(hipF*.054f-chestDip*.022f);
 out.neck=mixV(standingNeck,rideNeck,pelvisMove)+axis*(.095f*chestDip+.037f*hipF)
              +R*(-side*.076f*chestDip)+Y*(hipF*.059f-chestDip*.024f);
 out.chest.y-=compression*.85f;
 out.neck.y-=compression*.85f;
 // Lead with the upper body into both contact points rather than
 // stretching the anchored arms. Continuous blend starts before lock.
 for(int sweep=0;sweep<2;sweep++)for(int j=0;j<2;j++){
    const bool close=j==near;
    const float sign=j==0?-1.f:1.f;
    const float hold=close?phase(timing,.07f+slow,.42f+slow):phase(timing,.46f+slow,.85f+slow);
    const V grip=out.grip[j];
    const V d=grip-(out.chest+R*(sign*.178f));
    const float borrowed=min(.155f,max(0.f,d.length()-.539f))*phase(hold,.61f,1.f);
    const V move=d.normal()*borrowed;
    out.chest=out.chest+move;out.neck=out.neck+move;
 }
 out.up=(out.neck-out.chest).normal();out.right=cross(out.up,axis).normal();
 if(out.right.dot(R)<0)out.right=out.right*-1.f;
 out.forward=cross(out.right,out.up).normal();
 if(out.forward.dot(axis)<0)out.forward=out.forward*-1.f;
 for(int j=0;j<2;j++){
    const float sign=j==0?-1.f:1.f;
    const bool close=j==near;
    const V grip=out.grip[j];
    const V shoulder=out.chest+out.right*(sign*.178f)+out.up*.004f;
    const float hold=close?phase(timing,.07f+slow,.42f+slow):phase(timing,.46f+slow,.85f+slow);
    const V loose=out.chest+out.right*(sign*.191f)-out.up*.423f+out.forward*(.072f+d.bias*.22f);
    V wrist=mixV(loose,grip,hold);
    if(!close)wrist=wrist+out.forward*(sin(pi*hold)*.09f);
    const V desired=out.chest+out.right*(sign*.262f)-out.up*.238f+out.forward*(.118f+.081f*reach);
    const float gap=(shoulder-wrist).length();
    const bool fixed=hold>=.99999f&&gap<=.574f;
    out.contact[j]=fixed?1:hold<.99999f?hold:0;
    out.arms[j][0]=shoulder;
    out.arms[j][1]=softJoint(shoulder,wrist,desired,.277f,.291f,fixed);
    out.arms[j][2]=wrist;

    const V plant=floorAnkle(w,bike,s,{side*(width+(close?.105f:-.102f)),0,close?-.016f-d.approach*.30f:-.397f-d.approach*.30f});
    const V peg=anchor(bike,{sign*.181f,.289f,-.032f},8);
    V foot;
    if(close){
       const float step=phase(timing,nearPeel,.91f+slow);
       foot=mixV(plant,peg,step)+Y*(sin(pi*step)*(.127f+.23f*lift));
       out.planted[j]=step==0?1.f:0.f;
    }else{
       const float leaving=phase(timing,farPeel,.38f+slow+drift);
       const float clearance=phase(timing,.34f+slow,.58f+slow);
       const float traverse=phase(timing,.37f+slow,.68f+slow);
       const float settle=phase(timing,.59f+slow,.94f+slow);
       const V rear=mountSpace(bike,s,{side*(width*.81f),.62f+lift,-d.rearArc});
       const V highNear=mountSpace(bike,s,{side*.386f,1.039f+lift*.75f,-d.rearArc*.92f});
       const V highFar=mountSpace(bike,s,{-side*.332f,1.048f+lift*.49f,-d.rearArc*.78f});
       foot=mixV(mixV(plant,rear,leaving),highNear,clearance);
       foot=mixV(foot,highFar,traverse);foot=mixV(foot,peg,settle);
       out.planted[j]=leaving==0?1.f:0.f;
    }
    const V hip=out.pelvis+out.right*(sign*.102f)-Y*.015f;
    const V target=out.root+out.forward*(.17f+.26f*arc)+out.right*(sign*(.122f+.058f*arc))+Y*(.449f+.19f*hipF);
    // A planted ankle is an exact ground target. The crossing arc can
    // articulate up and over the saddle without touching wheel transforms.
    const bool lock=out.planted[j]>0||timing>=.998f;
    out.legs[j][0]=hip;out.legs[j][1]=softJoint(hip,foot,target,.429f,.430f,lock);
    out.legs[j][2]=foot;
 }
 return out;
}
// Seat, hand and foot contacts remain pinned to the physical frame; only
// torso and IK hints respond to velocity, turn, braking and acceleration.
inline KeyPose ridingPose(const Park&w,const Bike&bike,bool cop=false){
 State seated;seated.start(true,0,bike.yaw);
 auto q=poseAt(w,bike,seated,1.f);gripFrame(bike,q,cop);
 const auto f=bike.facing(),r=f.side();
 const float speed=bike.v.span(),s=teef_riding::postureSpeed(speed);
 const float lean=clamp(bike.steer*.65f+bike.yawSpeed*.25f+bike.corner.lean*.2f,-1.f,1.f)*clamp(speed/5.f);
 const bool city=!cop&&bike.vehicle==teef_riding::Vehicle::City;
 const float tuck=(city?.09f:.22f)*s;
 const float forward=tuck+clamp(bike.acc*.012f,-.065f,.045f);
 const V delta=f*forward+r*(lean*.10f)-Y*(s*.105f);
 q.chest=q.chest+delta;
 q.neck=q.neck+delta+f*(s*.035f)+r*(lean*.035f)-Y*(s*.015f);
 auto axes=[&]{
   q.up=(q.neck-q.chest).normal();
   q.right=cross(q.up,f).normal();if(q.right.dot(r)<0)q.right=q.right*-1;
   q.forward=cross(q.right,q.up).normal();if(q.forward.dot(f)<0)q.forward=q.forward*-1;
 };
 axes();
 for(int i=0;i<2;i++){
   const float side=i?1.f:-1.f;
   V grip=q.grip[i];
   V shoulder=q.chest+q.right*(side*.178f);
   // Upper-body borrowing keeps both hands reachable before final knee/elbow IK.
   V d=grip-shoulder;
   float n=d.length();
   if(n>.555f){V move=d*((n-.555f)/n);q.chest=q.chest+move;q.neck=q.neck+move;}
 }
 axes();
 for(int i=0;i<2;i++){
   const float side=i?1.f:-1.f;
   V grip=q.grip[i];
   V shoulder=q.chest+q.right*(side*.178f);
   q.arms[i][0]=shoulder;q.arms[i][2]=grip;
   q.arms[i][1]=softJoint(shoulder,q.arms[i][2],shoulder+q.right*(side*.10f)-Y*.255f+f*.09f,.277f,.291f,true);
   V foot=anchor(bike,{side*.181f,.289f,-.032f},8);
   if(city){
      const float phase=bike.travel*1.67f+i*pi;
      foot=anchor(bike,{side*.181f,.345f+.105f*sinf(phase),-.032f+.105f*cosf(phase)},0);
   }
   q.legs[i][0]=q.pelvis+q.right*(side*.102f)-Y*.015f;
   q.legs[i][2]=foot;
   q.legs[i][1]=softJoint(q.legs[i][0],q.legs[i][2],q.root+f*.38f+r*(side*.16f)+Y*.68f,.429f,.430f,true);
   q.contact[i]=1;q.planted[i]=0;
 }
 return q;
}
inline KeyPose pose(const Park&w,const Bike&bike,const State&s){return poseAt(w,bike,s,s.progress());}
inline KeyPose groundPose(const Park&w,const Bike&bike,const State&s){return poseAt(w,bike,s,s.mount?0.f:1.f);}
}

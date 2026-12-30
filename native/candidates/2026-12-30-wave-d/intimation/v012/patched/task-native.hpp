// Included inside teef_human. Frame bound to the actual source-bank shoulder,
// elbow, wrist, knuckle, and displayed-hand points, not a replacement skeleton.
inline float taskS(float v){v=clamp(v,0.f,1.f);return v*v*(3-2*v);}
inline bool taskFinite(V v){return std::isfinite(v.x)&&std::isfinite(v.y)&&std::isfinite(v.z);}
inline Quat taskSlerp(Quat a,Quat b,float t){
 if(t<=0)return a;if(t>=1)return b;
 float d=a.w*b.w+a.v.dot(b.v);if(d<0){b.w=-b.w;b.v=b.v*-1;d=-d;}
 float w1=1-t,w2=t;if(d<.9995f){float angle=acosf(clamp(d,-1.f,1.f)),div=sinf(angle);w1=sinf((1-t)*angle)/div;w2=sinf(t*angle)/div;}
 Quat c{a.w*w1+b.w*w2,a.v*w1+b.v*w2};float n=sqrtf(c.w*c.w+c.v.dot(c.v));c.w/=n;c.v=c.v/n;return c;
}
// Two spatial profiles over the existing one torso group: distributed lower
// trunk and independent upper thorax, plus per-source shoulder surface bands.
struct TaskSurface{
 const teef_char::BodyPose&p;float hip,shoulder,h,width; V pivot,mid,neck;Quat low,high,head;
 TaskSurface(const teef_char::BodyPose&P,const Person&src):p(P){
  hip=.5f*(src.seg[4].a.y+src.seg[25].a.y);shoulder=.5f*(src.seg[1].a.y+src.seg[22].a.y);h=max(.12f,shoulder-hip);width=.5f*fabsf(src.seg[22].a.x-src.seg[1].a.x);
  pivot={0,hip,0};mid={0,hip+.40f*h,0};neck={0,p.headPivotY,0};
  auto compose=[](float yaw,float pitch,float roll){return Quat::spin(Y,yaw).then(Quat::spin({1,0,0},pitch)).then(Quat::spin({0,0,1},roll));};
  low=compose(p.torsoYaw,p.torsoPitch+p.workPitch*.49f,p.torsoRoll);
  high=compose(p.workTwist,p.workPitch*.51f,0);
  head=compose(p.headYaw+p.workTwist*.38f,p.headPitch+p.workGaze,p.headRoll);
 }
 V at(V v)const{
  const float z=(v.y-hip)/h;float w=taskS(z),t=taskS((z-.32f)/.65f);
  V e=v+(high.apply(v-mid)+mid-v)*t;
  V q=e+(low.apply(e-pivot)+pivot-e)*w;
  float s=taskS((fabsf(v.x)/max(.09f,width)-.18f)/.75f)*taskS((z-.50f)/.46f)*(1-taskS((v.y-shoulder-.006f)/.169f));
  int k=v.x<0?0:1;return q+V{0,p.workLift[k],p.workAdvance[k]}*s;
 }
 float headBlend(V v)const{
  // The source neck is central, not a horizontal slice through both outside
  // shoulders. Let outer shoulder fabric keep its anchor over a broader band.
  float edge=taskS((fabsf(v.x)/max(.09f,width)-.27f)/.60f);
  return taskS((v.y-p.headPivotY+.060f-.055f*edge)/(.138f+.055f*edge));
 }
 V upper(V v)const{V t=at(v);float a=headBlend(v);return t+(at(neck)+head.apply(v-neck)-t)*a;}
 V normal(V v,V n)const{
  // Cofactor of source->deformed tangent space. Central differences are used
  // only on the opt-in torso group; all other native skin weights unchanged.
  if(v.y<=hip-.001f)return n;if(headBlend(v)>=1.f)return head.apply(n);
  constexpr float e=.0006f;V x=(upper(v+V{e,0,0})-upper(v-V{e,0,0}))/(2*e),y=(upper(v+V{0,e,0})-upper(v-V{0,e,0}))/(2*e),z=(upper(v+V{0,0,e})-upper(v-V{0,0,e}))/(2*e);
  return (cross(y,z)*n.x+cross(z,x)*n.y+cross(x,y)*n.z).normal();
 }
};
struct TaskHand{
 int j=0,k=0;Quat q{};V ref{};std::vector<unsigned> use; // pure hand subtree weights (not necessarily a single link)
 std::array<float,25> inset{};float witnessY=0,witnessZ=0;int count=0;
};
struct TaskPoseCache {
 std::array<std::array<std::array<TaskHand,2>,3>,10> goal;
 TaskPoseCache(){for(int who=0;who<10;who++){auto&P=population[who];auto&S=P.seg;
 for(int lod=0;lod<3;lod++)for(int si=0;si<2;si++){int j=1+21*si,k=S[j].a.x<0?0:1;float sign=k?1.f:-1.f;auto&g=goal[who][lod][k];g.j=j;g.k=k;auto&mesh=P.lod[lod];
  V wrist=S[j+2].a,rest=S[j+2].b-wrist;V aim={0,-.10f,1};aim=aim.normal();V across=S[j+9].a-S[j+18].a;auto q=Quat::arc(rest,aim);V b=q.apply(across);b=(b-aim*b.dot(aim)).normal();V a=(Y-aim*Y.dot(aim)).normal();q=q.then(Quat::spin(aim,atan2f(aim.dot(cross(b,a)),clamp(b.dot(a),-1.f,1.f))));g.q=q;V knuck=(S[j+9].a+S[j+12].a+S[j+15].a+S[j+18].a)*.25f;
  g.ref=q.apply((knuck-wrist)*.65f)+V{0,.005f,.016f};
  for(unsigned vi=0;vi<mesh.v.size();vi++){auto&v=mesh.v[vi];bool ok=true;for(int w=0;w<4&&v.weight[w];w++){int b=v.joint[w];ok&=b==j+2||(b>=j+6&&b<=j+20);}if(ok)g.use.push_back(vi);}
  g.count=g.use.size();
  for(int n=0;n<=24;n++){float curl=.28f*n/24;std::array<Link,43>L{};L[j+2]={q,q.apply(wrist)*-1.f};
   V axis=across.normal(),initial=(S[j+9].b-S[j+9].a).normal();if(cross(axis,initial).dot({-sign,.03f,0})<0)axis=axis*-1.f;
   for(int d=0;d<5;d++){Link parent=L[j+2];for(int l=0;l<3;l++){int b=j+6+3*d+l;V ax=d==0?(axis+initial*(.62f*sign)).normal():axis;
    auto nq=Quat::spin(ax,curl*(d==0?.40f:l==2?.77f:1.03f)*(.66f+.11f*d)).then(parent.q);
    auto pt=parent.at(S[b].a);L[b]={nq,pt-nq.apply(S[b].a)};parent=L[b];}}
   float mn=1e6f;for(auto idx:g.use){auto&v=mesh.v[idx];V pt{};for(int w=0;w<4&&v.weight[w];w++)pt=pt+L[v.joint[w]].at(v.p)*(v.weight[w]/255.f);
    if(pt.x*sign<mn){mn=pt.x*sign;if(n==24){g.witnessY=pt.y-g.ref.y;g.witnessZ=pt.z-g.ref.z;}}}
   g.inset[n]=mn;
  }
 }}}
};
inline const TaskPoseCache&taskPoseCache(){static const TaskPoseCache c;return c;}
inline bool taskNativeSolve(teef_char::BodyPose&p,unsigned who,int lod){
 if(!p.workTask)return true;if(p.tissue||!p.naturalWalk||!p.walkingHinge||!p.floorQuery||who>=10||lod<0||lod>2||p.payloadMass!=0)return false;
 const auto&S=population[who].seg;TaskSurface form(p,population[who]);auto world=[&](V v){return p.right*v.x+p.up*v.y+p.forward*v.z;};
 const V origin=p.pelvis-p.up*form.hip;const auto&cache=taskPoseCache().goal[who][lod];
 // This candidate deliberately supports a fixed, signed work-station frame only.
 if((p.workRight-p.right).length()>.0003f||(p.workForward-p.forward).length()>.0003f||!taskFinite(p.workCentre))return false;
 for(int k=0;k<2;k++){auto&g=cache[k];if(!g.count)return false;float sign=k?1.f:-1.f;int j=g.j;const auto &base=p.arms[k];
  V shoulder=origin+world(form.at(S[j].a));V neutralElbow=base[1]-base[0],neutralEnd=base[2]-base[0];
  const float w=p.workAim[k],curl=p.workCurl[k];if(!(w>=0&&w<=1&&curl>=0&&curl<=.28001f))return false;
  float ix=curl*24/.28f;int a=std::min(23,int(ix));float inset=g.inset[a]+(g.inset[a+1]-g.inset[a])*(ix-a);
  V wrist=p.workCentre+p.workRight*(sign*(p.workHalf.x-inset))-Y*g.ref.y-p.workForward*g.ref.z;
  V free=shoulder+neutralEnd,d=wrist-free;
  // Approach above the bench's back edge and outside the parcel face before
  // closing laterally. Reverse the corridor on withdraw; no diagonal clipping.
  const float lift=taskS(w/.40f),advance=taskS((w-.32f)/.68f),side=taskS(w),bulge=sinf(pi*w)*sinf(pi*w);
  V end=free+p.right*(d.dot(p.right)*side+sign*.091f*bulge)+p.up*(d.dot(p.up)*lift+.060f*bulge)+p.forward*(d.dot(p.forward)*advance-.135f*bulge*(1-taskS((w-.32f)/.42f)));
  if(w>=1.f)end=wrist;
  V pole=shoulder-p.up*.30f+p.right*(sign*.255f)-p.forward*.065f;
  V hint=lerp(shoulder+neutralElbow,pole,w);float u=(S[j+1].a-S[j].a).length(),l=(S[j+2].a-S[j+1].a).length();
  float dist=(end-shoulder).length();if(!taskFinite(end)||!std::isfinite(dist))return false;
  // Unloaded ordinary idle can be almost straight; preserve native IK's tiny
  // extension clamp while free. For acquired reach, fail instead of translating parcel.
  if(w>.995f&&(dist>u+l-.0011f||dist<fabsf(u-l)+.0021f))return false;
  if(p.workChain){
   // Advance around the back of the bench, not backwards towards the character
   // before coming forward. Orient the hinge by a unit *normal* transported
   // from the original neutral posture, rather than interpolating two poles
   // whose projection can cross zero and silently invert the arm.
   const float sidew=taskS(w),fw=taskS((w-.27f)/.73f),h=taskS(w/.47f);
   const float arch=4*w*(1-w),out=arch*arch;
   end=free+p.right*(d.dot(p.right)*sidew+sign*.073f*out)+
      p.up*(d.dot(p.up)*h+.064f*out)+p.forward*(d.dot(p.forward)*fw-.027f*out*(1-fw));
   if(w>=1)end=wrist;
   V axis=(end-shoulder).normal(),na=neutralEnd.normal();
   V n0=cross(neutralElbow,neutralEnd-neutralElbow).normal();
   if(n0.length()<.5f)return false;
   V transported=Quat::arc(na,axis).apply(n0);
   V desired=p.right*-1.f+p.forward*(-sign*.50f);
   desired=(desired-axis*desired.dot(axis)).normal();
   if(desired.length()<.5f||desired.dot(transported)<-.40f)return false;
   V normal=lerp(transported,desired,taskS(w)).normal();
   V bend=cross(axis,normal).normal();
   if(bend.length()<.99f||!taskFinite(bend))return false;
   hint=shoulder+bend*.25f;
  }
  V elbow=ik(shoulder,end,hint,u,l);p.arms[k][0]=shoulder;p.arms[k][1]=elbow;p.arms[k][2]=end;
 }p.chest=origin+world(form.at({0,form.hip+.30f,0}));p.neck=origin+world(form.at({0,p.headPivotY,0}));return true;
}

// Complete a longitudinal swing with a signed roll about the segment.
// Tangent frame computed from real source axes, not synthetic endpoint hints.
inline Quat taskOrient(V axis0,V axis1,V tangent0,V tangent1){
 axis0=axis0.normal();axis1=axis1.normal();Quat q=Quat::arc(axis0,axis1);
 V b=q.apply(tangent0);b=(b-axis1*b.dot(axis1)).normal();
 V a=(tangent1-axis1*tangent1.dot(axis1)).normal();
 return q.then(Quat::spin(axis1,atan2f(axis1.dot(cross(b,a)),clamp(b.dot(a),-1.f,1.f))));
}
struct TaskChain {Quat upper,fore,palm;};
inline TaskChain taskArmFrame(V sh0,V el0,V wr0,V hand0,V sh,V el,V wr,Quat goal,float weight){
 V u0=(el0-sh0).normal(),f0=(wr0-el0).normal(),u=(el-sh).normal(),f=(wr-el).normal();
 V n0=cross(u0,f0).normal(),n=cross(u,f).normal();
 auto upper=taskOrient(u0,u,n0,n);
 // The radius/ulna are not separate source links. Pronation is carried by
 // the existing forearm, about its own long axis; the hand *inherits* roll.
 auto hinge=taskOrient(f0,f,n0,n);
 // Transport the desired palm back onto the actual forearm axis to find the
 // forearm roll needed for contact. Both rotations map f0 exactly to f.
 auto oriented=goal.then(Quat::arc(goal.apply(f0),f));
 float blend=taskS(weight);
 auto fore=taskSlerp(hinge,oriented,blend);
 // The wrist swings from its own parent only, ending in the measured box grip.
 // Exclude artificial axial spin at the wrist while still closing on the face.
 auto palm=fore;
 if(weight>0){auto desiredSwing=Quat::arc(f,goal.apply(f0));palm=fore.then(taskSlerp(Quat{},desiredSwing,blend));}
 if(weight>=1)palm=goal;
 return {upper,fore,palm};
}

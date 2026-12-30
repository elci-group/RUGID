#pragma once
#include <stdexcept>
#include "human-pose.hpp"
#include "tissue-topology.hpp"
namespace teef_human {
struct Quat{
 float w=1;V v{};
 V apply(V p)const{V u=cross(v,p)*2.f;return p+u*w+cross(v,u);}
 Quat then(Quat b)const{return {b.w*w-b.v.dot(v),v*b.w+b.v*w+cross(b.v,v)};}
 static Quat spin(V axis,float ang){return {cosf(ang*.5f),axis.normal()*sinf(ang*.5f)};}
 static Quat arc(V from,V to){from=from.normal();to=to.normal();float c=clamp(from.dot(to),-1.f,1.f);if(c<-.9999f)return spin(cross(from,fabsf(from.y)<.9f?Y:V{1,0,0}).normal(),pi);float q=sqrtf(2.f*(1.f+c));return {q*.5f,cross(from,to)/q};}
};
struct Link {Quat q;V t;V at(V p)const{return q.apply(p)+t;}};
inline Link attach(V ra,V rb,V a,V b){auto q=Quat::arc(rb-ra,b-a);return {q,a-q.apply(ra)};}
inline V ik(V a,V &e,V hint,float u,float l){V axis=e-a;float dist=clamp(axis.length(),fabsf(u-l)+.002f,u+l-.001f);axis=axis.normal();if(axis.length()<.1f)axis={0,-1,0};V bend=hint-a-axis*((hint-a).dot(axis));if(bend.length()<.001f)bend=cross(axis,{1,0,0});bend=bend.normal();float h=(u*u+dist*dist-l*l)/(2.f*dist);e=a+axis*dist;return a+axis*h+bend*sqrtf(max(0.f,u*u-h*h));}
inline std::array<uint64_t,10> submissions{},drawnTris{};
inline int roster=0;
inline std::function<float(V)> auditFloor;
inline bool auditMode=false;inline int auditTick=0,auditActor=0,auditMove=0;
inline float auditPhase=0;
inline std::array<std::array<std::array<std::vector<unsigned>,2>,3>,10> auditShoe{};
inline bool soleMode=false;
inline bool auditShoeInit=false;
inline void auditBuildShoe(){
 if(auditShoeInit)return;
 for(unsigned i=0;i<10;i++)for(unsigned l=0;l<3;l++){auto&p=population[i];const auto& mesh=p.lod[l];std::vector<uint8_t> marked(mesh.v.size(),0);
  for(auto&f:mesh.f){auto&name=p.mats[f.mat].name;if(name.find(".trainers")==std::string::npos&&name.find(".shoes")==std::string::npos)continue;for(auto idx:f.i)marked[idx]=1;}
  for(unsigned j=0;j<mesh.v.size();j++)if(marked[j])auditShoe[i][l][mesh.v[j].p.x<0?0:1].push_back(j);
 }
 auditShoeInit=true;
}
#include "walk-sole.hpp"
#include "walk-ground.hpp"
#include "walk-knee.hpp"
#include "orientation-native.hpp"
#include "task-native.hpp"
#include "ladder-native.hpp"
// Render-only interval: true link lengths, fixed baseline wrist points and
// connected feasible interval containing zero. No authored motion changes.
#ifdef RUGID_WALK_QA
inline std::vector<V>*taskSurfaceAudit=nullptr;
#endif
struct VisualPelvis {
 static float upperBound(V delta,V direction,float lo,float hi){
   const double A=double(direction.dot(direction)),B=double(delta.dot(direction));
   const double C=double(delta.dot(delta));
   if(A<.5||!std::isfinite(A+B+C))return 0;
   const double maxDisc=B*B-A*(C-double(hi)*hi);
   if(maxDisc<0)return 0;
   double end=(-B+sqrt(maxDisc))/A;
   // The minimum-radius forbidden interval is open. Stop at its first
   // positive entrance rather than jumping to its far side.
   const double minDisc=B*B-A*(C-double(lo)*lo);
   if(minDisc>0){
      const double left=(-B-sqrt(minDisc))/A,right=(-B+sqrt(minDisc))/A;
      if(right>0&&left<end)end=std::min(end,std::max(0.,left));
   }
   return float(std::max(0.,std::min(.030,end)));
 }
 struct Setup{
   V r,up,fw,origin;float hipY,py;
   V axis(V v)const{return r*v.x+up*v.y+fw*v.z;}
   V local(V v)const{return {v.dot(r),v.dot(up),v.dot(fw)};}
 };
 static Setup setup(const teef_char::BodyPose&pose,const Person&p,bool flatFeet){
   Setup q{pose.right.normal(),pose.up.normal(),pose.forward.normal(),{},0,0};
   q.r=(q.r-q.up*q.up.dot(q.r)).normal();q.fw=(q.fw-q.r*q.r.dot(q.fw)-q.up*q.up.dot(q.fw)).normal();
   auto&S=p.seg;q.hipY=.5f*(S[4].a.y+S[25].a.y);q.py=(pose.pelvis-pose.root).dot(q.up);
   q.origin=pose.pelvis-q.up*q.hipY;
   if(!flatFeet&&q.py>.60f&&q.py<1.15f)q.origin=q.origin+q.up*(q.hipY-.89f);
   return q;
 }
 static void anchors(const teef_char::BodyPose&pose,const Person&p,const Setup&q,V (&out)[2]){
   auto&S=p.seg;
   for(int si=0;si<2;si++){
      int j=1+si*21,k=S[j].a.x<0?0:1;
      V a=S[j].a,elbow=S[j+1].a,wrist=S[j+2].a;
      V end=a+q.local(pose.arms[k][2]-pose.arms[k][0]);
      V hint=a+q.local(pose.arms[k][1]-pose.arms[k][0]);
      ik(a,end,hint,(elbow-a).length(),(wrist-elbow).length());out[k]=end;
   }
 }
 static bool anchorSafe(const teef_char::BodyPose&pose,const Person&p,const Setup&q,const V (&anchor)[2],float d){
   if(d==0)return true;
   auto&S=p.seg;const V shiftedOrigin=q.origin-Y*d,shift=q.local(Y*d);
   for(int si=0;si<2;si++){
      int j=1+si*21,k=S[j].a.x<0?0:1;V a=S[j].a,elbow=S[j+1].a,wrist=S[j+2].a;
      V end=anchor[k]+shift,desired=end;
      V hint=a+q.local(pose.arms[k][1]-pose.arms[k][0]);
      ik(a,end,hint,(elbow-a).length(),(wrist-elbow).length());
      if((end-desired).length()>.000075f || (shiftedOrigin+q.axis(end)-(q.origin+q.axis(anchor[k]))).length()>.00017f)return false;
   }
   return true;
 }
 // Exactly one update per simulation tick, independent of how often a
 // frame is rendered. Rate-limit the display-only value, then enforce
 // current feasibility. A genuine feasible-bound drop may require faster
 // release; this is measured rather than silently stretching the rig.
 float previous=0,diagnosticLimit=0,diagnosticPreGuard=0;
 void step(teef_char::BodyPose&pose,unsigned who,bool flatFeet){
   auto&p=population[who%10];auto&S=p.seg;Setup q=setup(pose,p,flatFeet);
   float requested=0;V anchor[2]{};anchors(pose,p,q,anchor);
   if(!flatFeet&&auditFloor&&q.py>.60f&&q.py<1.15f){
      auditBuildShoe();auto&m=p.lod[0];
      for(int si=0;si<2;si++){
         int j=1+si*21,k=S[j].a.x<0?0:1,b=j+3;V target=pose.legs[k][2];
         float nominal=target.y-auditFloor(target)-.104f,weight=clamp(1.f-fabsf(nominal)/.012f,0.f,1.f);
         weight=weight*weight*(3.f-2.f*weight);
         if(weight<1e-5f||auditShoe[who%10][0][k].empty())continue;
         float restSole=1e6f;for(unsigned vi:auditShoe[who%10][0][k])restSole=std::min(restSole,m.v[vi].p.y);
         float depth=clamp(S[b+2].a.y-restSole,.02f,.20f);
         V hip=q.origin+q.axis(S[b].a),delta=target-hip;
         float radius=(S[b+1].a-S[b].a).length()+(S[b+2].a-S[b+1].a).length()-.0012f;
         float h2=delta.x*delta.x+delta.z*delta.z;
         if(radius*radius<=h2)continue;
         float gap=hip.y-sqrtf(radius*radius-h2)-(auditFloor(target)+depth);
         requested=std::max(requested,std::max(0.f,gap)*weight);
      }
   }
   requested=clamp(requested,0.f,.030f);
   float limit=.030f;V dir=q.local(Y);
   for(int si=0;si<2;si++){
      int j=1+si*21,k=S[j].a.x<0?0:1;V a=S[j].a,ev=S[j+1].a,w=S[j+2].a;
      float u=(ev-a).length(),l=(w-ev).length();
      limit=std::min(limit,upperBound(anchor[k]-a,dir,fabsf(u-l)+.002f,u+l-.001f));
   }
   diagnosticLimit=limit;
   float choice=std::min(limit,clamp(requested,previous-.002f,previous+.002f));
   choice=clamp(choice,0.f,.030f);
   diagnosticPreGuard=choice;
   if(!anchorSafe(pose,p,q,anchor,choice)){
      // Only numerical residual after analytical admission: search [0,choice]
      // for a checked feasible value. Do not alter anchors or segment length.
      float low=0,high=choice;
      for(int i=0;i<13;i++){float mid=(low+high)*.5f;if(anchorSafe(pose,p,q,anchor,mid))low=mid;else high=mid;}
      choice=low;
   }
   if(choice<.0001f)choice=0;
   previous=choice;
   pose.visualPelvisValid=true;pose.visualPelvisRequested=requested;pose.visualPelvisDown=choice;
 }
};
#ifdef RUGID_WALK_QA
struct NaturalWalkAudit {double maxLengthError=0,maxFootError=0,maxWristError=0,maxShoulderError=0,minSole=1e9;uint64_t lengthChecks=0,feet=0,wrists=0,vertices=0,nonfinite=0,headVertices=0;V headPoint{};};
inline NaturalWalkAudit walkAudit;
struct KneePoint {V a,m,e;};inline std::array<KneePoint,2> kneeActual{};inline std::array<Link,43> turnActualLinks{};inline teef_char::BodyPose resolvedNativePose;
// Test bypass is after actual native skinning, before raster. Indexed source shoe vertices only.
inline bool contactAuditOnly=false;inline GroundReport groundAudit;inline std::array<std::vector<V>,2> emittedShoe;
#endif
inline void draw(Frame&f,const teef_char::BodyPose&input,unsigned who,bool flatFeet=false){
 if(!load())return;
 who%=10;Person&p=population[who];auto&S=p.seg;float dist=(f.eye-input.root).length();
 int lod=auditMode?0:dist<10.5f?0:dist<31?1:2;teef_char::BodyPose farPose{};bool farShoe=lod&&!input.ladderTask&&input.naturalWalk&&input.rollingShoe&&!input.tissue;
 if(farShoe){farPose=input;fitShoeLod(farPose,who,lod);}
 bool groundFit=!input.ladderTask&&input.naturalWalk&&input.rollingShoe&&!input.tissue&&input.floorQuery;
 if(groundFit){
  if(!farShoe)farPose=input;
  GroundReport report;
  if(!resolveGround(farPose,who,lod,report)){
#ifdef RUGID_WALK_QA
   groundAudit={};groundAudit.invalid=1;
   emittedShoe[0].clear();emittedShoe[1].clear();
#endif
   // No unsafe approximation is displayed on the opt-in path. Caller must
   // reject an unsupported pose and keep the previous supported state.
   return;}
#ifdef RUGID_WALK_QA
  groundAudit=std::move(report);
#endif
 }
 const bool hinge=!input.ladderTask&&input.naturalWalk&&input.walkingHinge&&input.rollingShoe&&!input.tissue;
 if(hinge){if(!farShoe&&!groundFit)farPose=input;if(!WalkHinge::fit(farPose,who)){
#ifdef RUGID_WALK_QA
  groundAudit.valid=false;groundAudit.invalid=9;emittedShoe[0].clear();emittedShoe[1].clear();
#endif
  return;}}
 if(input.workTask){if(!farShoe&&!groundFit&&!hinge)farPose=input;
  if(!taskNativeSolve(farPose,who,lod)){ 
#ifdef RUGID_WALK_QA
   groundAudit.valid=false;groundAudit.invalid=11;
#endif
   return;}
 }
 if(input.ladderTask){farPose=input;if(!ladderFit(farPose,who,lod)){
#ifdef RUGID_WALK_QA
  groundAudit.valid=false;groundAudit.invalid=19;
#endif
  return;} 
#ifdef RUGID_WALK_QA
 groundAudit.valid=true;
#endif
 }
 const auto&pose=(input.ladderTask||input.workTask||farShoe||groundFit||hinge)?farPose:input;Lod&m=p.lod[lod];std::array<Link,43> links{};
 V r=pose.right.normal(),up=pose.up.normal(),fw=pose.forward.normal();r=(r-up*up.dot(r)).normal();fw=(fw-r*r.dot(fw)-up*up.dot(fw)).normal();
 auto axis=[&](V v){return r*v.x+up*v.y+fw*v.z;};
 float hipY=.5f*(S[4].a.y+S[25].a.y);
 // Anchor real segment lengths; never scale anatomy to a fixed animation skeleton.
 V pitch=pose.pelvis-pose.root;float py=pitch.dot(up);
 V origin=pose.pelvis-up*hipY;
 if(!hinge&&!flatFeet&&py>.60f&&py<1.15f){float delta=(hipY-.89f);origin=origin+up*delta;}
 // Isolated visual pelvis calibration from each approved master, not a
 // simulation/collider change. Downward correction only for planted feet
 // where the actual rig cannot reach the local floor, and only where both
 // baseline rendered hand anchors remain reachable with the same lengths.
 V anchorLocal[2]{};
 bool calibrated=false;
 float pelvisDown=0, requestedDown=0;
 if(!hinge && soleMode && pose.visualPelvisValid && getenv("TEEF_MOTION_CONTINUOUS")){
   requestedDown=pose.visualPelvisRequested;pelvisDown=pose.visualPelvisDown;
   if(pelvisDown>.0001f){
      auto q=VisualPelvis::setup(pose,p,flatFeet);
      VisualPelvis::anchors(pose,p,q,anchorLocal);
      const V local=q.local(Y*pelvisDown);
      origin=origin-Y*pelvisDown;
      for(auto &end:anchorLocal)end=end+local;
      calibrated=true;
   }
 } else if(!hinge && soleMode && !flatFeet && auditFloor && py>.60f&&py<1.15f &&
    getenv("TEEF_MOTION_PELVIS")){
   auditBuildShoe();
   const auto ease=[](float x){x=clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
   for(int si=0;si<2;si++){
     const int j=1+si*21,k=S[j].a.x<0?0:1,b=j+3;
     const V target=pose.legs[k][2];
     const float nominal=target.y-auditFloor(target)-.104f;
     const float weight=ease(1.f-fabsf(nominal)/.012f);
     if(weight<1e-5f||auditShoe[who][lod][k].empty())continue;
     float restSole=1e6f;
     for(unsigned vi:auditShoe[who][lod][k])
       restSole=std::min(restSole,m.v[vi].p.y);
     const float depth=clamp(S[b+2].a.y-restSole,.02f,.20f);
     const V hip=origin+axis(S[b].a);
     const V delta=target-hip;
     const float radius=(S[b+1].a-S[b].a).length()+(S[b+2].a-S[b+1].a).length()-.0012f;
     const float h2=delta.x*delta.x+delta.z*delta.z;
     if(radius*radius<=h2)continue;
     const float minY=hip.y-sqrtf(radius*radius-h2);
     const float gap=minY-(auditFloor(target)+depth);
     requestedDown=std::max(requestedDown,std::max(0.f,gap)*weight);
   }
   requestedDown=clamp(requestedDown,0.f,.030f);
   if(requestedDown>.0001f){
     // Recreate the exact original solved hand anchors, without altering
     // the authored target positions, action state, or bone lengths.
     for(int si=0;si<2;si++){
       int j=1+si*21,k=S[j].a.x<0?0:1;
       const V a=S[j].a,elbow=S[j+1].a,wrist=S[j+2].a;
       const V *t=pose.arms[k];
       const V d=t[2]-t[0],h=t[1]-t[0];
       V end=a+V{d.dot(r),d.dot(up),d.dot(fw)};
       const V hint=a+V{h.dot(r),h.dot(up),h.dot(fw)};
       ik(a,end,hint,(elbow-a).length(),(wrist-elbow).length());
       anchorLocal[k]=end;
     }
     // Bounded deterministic backoff: never accept an endpoint that is
     // infeasible for an unchanged rig (0.25 mm numerical tolerance).
     V desiredShift{};
     for(int attempt=0;attempt<5;attempt++){
       const float down=requestedDown*powf(.5f,float(attempt));
       V local={down*r.y,down*up.y,down*fw.y};
       bool feasible=true;
       for(int si=0;si<2;si++){
         int j=1+si*21,k=S[j].a.x<0?0:1;
         V a=S[j].a,elbow=S[j+1].a,wrist=S[j+2].a;
         const V h=pose.arms[k][1]-pose.arms[k][0];
         V hint=a+V{h.dot(r),h.dot(up),h.dot(fw)};
         V end=anchorLocal[k]+local,desired=end;
         ik(a,end,hint,(elbow-a).length(),(wrist-elbow).length());
         feasible &= (end-desired).length()<=.00025f;
       }
       if(feasible){pelvisDown=down;desiredShift=local;break;}
     }
     if(pelvisDown>.0001f){
       origin=origin-Y*pelvisDown;
       for(auto &end:anchorLocal)end=end+desiredShift;
       calibrated=true;
     }
   }
 }
 if(auditMode)printf("PELVIS,%d,%d,%u,%.7f,%.7f\n",auditTick,auditActor,who,requestedDown,pelvisDown);
 auto inv=[&](V v){v=v-origin;return V{v.dot(r),v.dot(up),v.dot(fw)};};
 // Ordinary visual pose: twist and lean torso about the actual hip centre,
 // stabilise head independently about measured source-relative neck level.
 // This is source-mesh skin deformation and not a physical collision update.
 const bool natural=pose.naturalWalk&&!pose.tissue;
 const float shoulderY=.5f*(S[1].a.y+S[22].a.y);
 const V pivot{0,hipY,0},neckPivot{0,pose.headPivotY,0};
 auto tq=Quat::spin(Y,pose.torsoYaw).then(Quat::spin(V{1,0,0},pose.torsoPitch)).then(Quat::spin(V{0,0,1},pose.torsoRoll));
 auto hq=Quat::spin(Y,pose.headYaw).then(Quat::spin(V{1,0,0},pose.headPitch)).then(Quat::spin(V{0,0,1},pose.headRoll));
 auto ease=[](float t){t=clamp(t,0.f,1.f);return t*t*(3-2*t);};
 TaskSurface taskForm(pose,p);
 auto torsoAt=[&](V v){if(pose.workTask)return taskForm.at(v);float w=ease((v.y-hipY)/max(.08f,shoulderY-hipY));return v+(tq.apply(v-pivot)+pivot-v)*w;};
 auto upperAt=[&](V v){if(pose.workTask)return taskForm.upper(v);V t=torsoAt(v);float w=ease((v.y-pose.headPivotY+.035f)/.085f);return t+(torsoAt(neckPivot)+hq.apply(v-neckPivot)-t)*w;};
 auto upperN=[&](V v,V n){if(pose.workTask)return taskForm.normal(v,n);float w=ease((v.y-hipY)/max(.08f,shoulderY-hipY));V t=n+(tq.apply(n)-n)*w;float a=ease((v.y-pose.headPivotY+.035f)/.085f);return t+(hq.apply(n)-t)*a;};

 for(int si=0;si<2;si++){int j=1+si*21;float sign=S[j].a.x<0?-1:1;int k=sign<0?0:1;
  for(int leg=0;leg<2;leg++){
   int b=j+leg*3;const V*target=leg?pose.legs[k]:pose.arms[k];
   V a=S[b].a,restElbow=S[b+1].a,wrist=S[b+2].a;
   const V restA=a;if(natural&&!leg)a=torsoAt(a);
   // Transfer offsets, not idealised absolute skeleton lengths, around each master shoulder/hip.
   V end=leg?inv(target[2]):a+V{(target[2]-target[0]).dot(r),(target[2]-target[0]).dot(up),(target[2]-target[0]).dot(fw)};
   if(!leg&&calibrated)end=anchorLocal[k];
   V hint=a+V{(target[1]-target[0]).dot(r),(target[1]-target[0]).dot(up),(target[1]-target[0]).dot(fw)};
   V mid=leg&&hinge?WalkHinge::solve(a,end,hint,(restElbow-restA).length(),(wrist-restElbow).length()):ik(a,end,hint,(restElbow-restA).length(),(wrist-restElbow).length());
   links[b]=attach(restA,restElbow,a,mid); links[b+1]=attach(restElbow,wrist,mid,end);
   if(leg&&pose.ladderTask){V n0=cross(restElbow-restA,wrist-restElbow).normal(),n=cross(mid-a,end-mid).normal();
     if(n0.length()>.5f&&n.length()>.5f){auto u=taskOrient(restElbow-restA,mid-a,n0,n),v=taskOrient(wrist-restElbow,end-mid,n0,n);links[b]={u,a-u.apply(restA)};links[b+1]={v,mid-v.apply(restElbow)};}}
   if(leg&&hinge&&pose.turningWalk){ // single bounded thigh-axis twist; no new knee/ankle axial owner
    auto q=links[b].q.then(Quat::spin(mid-a,clamp(pose.thighTwist[k],-.12f,.12f)));
    links[b]={q,a-q.apply(restA)};
   }
   V restDir=S[b+2].b-wrist;
   if(leg){Quat q{};
    if(natural&&pose.rollingShoe&&!pose.ladderTask){
     auto local=[&](V v){return V{v.dot(r),v.dot(up),v.dot(fw)};};
     V n=local(pose.shoeUp[k]),z=local(pose.shoeForward[k]);auto a=Quat::arc(Y,n);V wz=a.apply({0,0,1});float twist=atan2f(n.dot(cross(wz,z)),wz.dot(z));
     q=Quat::spin(V{1,0,0},pose.footPitch[k]).then(a).then(Quat::spin(n,twist));}
    links[b+2]={q,end-q.apply(wrist)};}
   else{
    V fore=(end-mid).normal();float guard=clamp(pose.handGuard);
    V handAim=(fore*(1.f-.28f*guard)+V{-.12f*sign,.16f,.34f}*guard).normal();
    auto q=Quat::arc(restDir,handAim);
    // Define palm roll explicitly: back of wrist faces out in guard, no inside-out palms.
    int finger0=j+6;V axisAcross=S[finger0+3].a-S[finger0+12].a;
    V orient=q.apply(axisAcross);orient=(orient-handAim*orient.dot(handAim)).normal();
    V desired={-.25f*sign,.84f,.22f};desired=(desired-handAim*desired.dot(handAim)).normal();
    if(guard>.01f&&desired.length()>.1f){float ang=atan2f(handAim.dot(cross(orient,desired)),clamp(orient.dot(desired),-1.f,1.f));q=q.then(Quat::spin(handAim,guard*ang));}
    if(pose.ladderTask){
     auto frame=taskArmFrame(restA,restElbow,wrist,restDir,a,mid,end,ladderCache().data[who][lod][k].palm,1);
     links[b]={frame.upper,a-frame.upper.apply(restA)};links[b+1]={frame.fore,mid-frame.fore.apply(restElbow)};q=frame.palm;
    }
    if(pose.workTask){auto&goal=taskPoseCache().goal[who][lod][k];
     if(pose.workChain){auto frame=taskArmFrame(restA,restElbow,wrist,restDir,a,mid,end,goal.q,pose.workAim[k]);
      links[b]={frame.upper,a-frame.upper.apply(restA)};
      links[b+1]={frame.fore,mid-frame.fore.apply(restElbow)};q=frame.palm;
     }else q=taskSlerp(q,goal.q,taskS(pose.workAim[k]/.66f));
    }
    links[b+2]={q,end-q.apply(wrist)};
    V digitAxis=axisAcross.normal();V initial=(S[finger0+3].b-S[finger0+3].a).normal();
    V flex=cross(digitAxis,initial).normal();
    V palm=(S[finger0].a-S[finger0+6].a).normal(); // bend towards palm side; MH palms face torso in A pose
    V inward={-sign,.03f,0};if(flex.dot(inward)<0)digitAxis=digitAxis*-1.f;
    for(int d=0;d<5;d++){Link parent=links[b+2];for(int k2=0;k2<3;k2++){int n=finger0+3*d+k2;V ax=d==0?(digitAxis+initial*(.62f*sign)).normal():digitAxis;
      float ang=clamp(pose.ladderTask?.47f:pose.workTask?pose.workCurl[k]:pose.handClose)*(d==0?.40f:k2==2?.77f:1.03f); if(natural&&pose.rollingShoe)ang*=.66f+.11f*d;auto nq=Quat::spin(ax,ang).then(parent.q);
      V np=parent.at(S[n].a);links[n]={nq,np-nq.apply(S[n].a)};parent=links[n];}}
   }
  }
 }
 // Point-equivalent swing-foot orientation, bounded by real shoe-surface clearance.
 if(natural&&!pose.rollingShoe){
   auditBuildShoe();
   for(int si=0;si<2;si++){int j=1+si*21,k=S[j].a.x<0?0:1,b=j+5;
     float desired=pose.footPitch[k];if(fabsf(desired)<1e-5f)continue;
     const V rest=S[b].a,ankle=links[b].at(rest);const Link neutral=links[b];
     auto minY=[&](){float mn=1e6f;for(unsigned vi:auditShoe[who][lod][k]){const auto&v=m.v[vi];V pt{};for(int n=0;n<4&&v.weight[n];n++)pt=pt+links[v.joint[n]].at(v.p)*(v.weight[n]/255.f);mn=std::min(mn,(origin+axis(pt)).y);}return mn;};
     const float baseline=minY();
     for(float factor:{1.f,.75f,.5f,.25f,0.f}){auto q=Quat::spin(V{1,0,0},desired*factor);links[b]={q,ankle-q.apply(rest)};
       if(minY()>=std::min(baseline,pose.soleFloor[k])-.00001f)break;links[b]=neutral;}
   }
 }
 // Isolated renderer-only correction. Evaluate actual skinned shoe
 // vertices before rasterization. No hit/collider/root/upper-body changes.
 if(!hinge && soleMode && !flatFeet && auditFloor){
   auditBuildShoe();
   auto shoeMin=[&](int k){
     float clearance=1e6f;
     for(unsigned i:auditShoe[who][lod][k]){
       const auto&v=m.v[i];V pt{};
       for(int b=0;b<4&&v.weight[b];b++)pt=pt+links[v.joint[b]].at(v.p)*(v.weight[b]/255.f);
       V q=origin+axis(pt);
       clearance=std::min(clearance,q.y-auditFloor(q));
     }
     return clearance;
   };
   for(int si=0;si<2;si++){
     const int j=1+si*21,k=S[j].a.x<0?0:1,b=j+3;
     const V target=pose.legs[k][2];
     const float nominal=target.y-auditFloor(target)-.104f;
     if(fabsf(nominal)>.002f||auditShoe[who][lod][k].empty())continue;
     const float initial=shoeMin(k);
     if(!std::isfinite(initial)||fabsf(initial)<.0015f||fabsf(initial)>.20f)continue;
     const V origFoot=origin+axis(links[b+2].at(S[b+2].a));
     std::array<Link,3> original{links[b],links[b+1],links[b+2]},best=original;
     float bestErr=fabsf(initial),bestDy=0;
     // Fixed rendered x/z: derive the reachable vertical interval from
     // the actual rig's limb lengths. Never change upper body/world state.
     const V a=S[b].a, mid=S[b+1].a, rest=S[b+2].a;
     const float u=(mid-a).length(),l=(rest-mid).length();
     const V hip=origin+axis(a),delta=origFoot-hip;
     const float radius=u+l-.0012f;
     const float span2=delta.x*delta.x+delta.z*delta.z;
     if(radius*radius<=span2)continue;
     const float vertical=sqrtf(radius*radius-span2);
     const float lo=std::max(-.10f,hip.y-vertical-origFoot.y);
     const float hi=std::min(.10f,hip.y+vertical-origFoot.y);
     if(lo>hi)continue;
     const V h=pose.legs[k][1]-pose.legs[k][0];
     const V hint=a+V{h.dot(r),h.dot(up),h.dot(fw)};
     float bestClear=initial;
     auto trial=[&](float dy){
       dy=clamp(dy,lo,hi);
       if(fabsf(dy-bestDy)<.0001f)return;
       V dest=inv(origFoot+Y*dy);
       V joint=ik(a,dest,hint,u,l);
       const V foot=origin+axis(dest);
       // Reject reach-bound lateral shifts *before* shoe vertex evaluation.
       if((foot-origFoot).span()>.0005f)return;
       links[b]=attach(a,mid,a,joint);
       links[b+1]=attach(mid,rest,joint,dest);
       links[b+2]={Quat{},dest-rest};
       const float clearance=shoeMin(k),err=fabsf(clearance);
       if(clearance>=std::min(initial,-.0015f)&&err+1e-6f<bestErr){
         bestErr=err;bestDy=dy;bestClear=clearance;
         best={links[b],links[b+1],links[b+2]};
       }
     };
     // At most three evaluations, with a half-step guard when direct
     // displacement hits a terrain/weighted-shoe limit.
     trial(-initial);
     if(bestErr>.0015f)trial(bestDy-bestClear*.5f);
     if(bestErr>.0015f)trial(bestDy-bestClear);
     for(int i=0;i<3;i++)links[b+i]=best[i];
     // Report the resolved interval before any optional orientation pilot.
     // Reach-saturated gap is evidence to improve a later rig fit, not a
     // licence to stretch a limb or move the simulation root.
     const float prePitch=shoeMin(k),wanted=-initial;
     if(auditMode)printf("REACH,%d,%d,%u,%d,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f\n",auditTick,auditActor,who,k,initial,lo,hi,bestDy,prePitch,wanted,u+l);
     // Distinguish individual rig height from stance width. Compute the
     // theoretical vertical-only clearance limit with the same real bone lengths.
     const V curFoot=origin+axis(links[b+2].at(rest));
     const V horizontal={curFoot.x-hip.x,0,curFoot.z-hip.z};
     const float span=horizontal.length();
     const float restHipOffset=hipY-.89f;
     const float verticalImpossible=hip.y-radius-(curFoot.y-prePitch);
     if(auditMode)printf("ORIGIN,%d,%d,%u,%d,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f\n",auditTick,auditActor,who,k,restHipOffset,hip.y,span,verticalImpossible,prePitch,radius);
     // Bounded display-only inward adjustment for unreachable planted foot.
     // Preserve appearance and rig dimensions; no simulation/state change.
     // Fade the maximum shift near the residual threshold; never move the hip.
     if(getenv("TEEF_MOTION_REACH_INWARD") && prePitch>.025f && span>.001f){
       const float fade=clamp((prePitch-.025f)/.025f,0.f,1.f);
       const float move=std::min(span,.012f*fade*fade*(3.f-2.f*fade));
       const V toward=horizontal/span;
       V destWorld=curFoot-toward*move-Y*prePitch;
       const V planar={destWorld.x-hip.x,0,destWorld.z-hip.z};
       const float available=sqrtf(std::max(0.f,radius*radius-planar.dot(planar)));
       destWorld.y=std::max(destWorld.y,hip.y-available);
       V local=inv(destWorld),joint=ik(a,local,hint,u,l);
       std::array<Link,3> before{links[b],links[b+1],links[b+2]};
       links[b]=attach(a,mid,a,joint);links[b+1]=attach(mid,rest,joint,local);links[b+2]={Quat{},local-rest};
       const V after=origin+axis(local);const float clear=shoeMin(k);
       if((after-curFoot).span()>.0125f||clear<-.0015f||fabsf(clear)+1e-6f>=fabsf(prePitch)){
         for(int i=0;i<3;i++)links[b+i]=before[i];
       }
     }
     // Optional shoe-only orientation pilot for a small residual. Keep the
     // achieved ankle exactly anchored, do not tilt a floating shoe to fake
     // long-leg contact. Judge heel and toe regions jointly, not just the
     // single lowest vertex; accept no added penetration.
     if(!getenv("TEEF_MOTION_PITCH")||prePitch<.0015f||prePitch>.025f)continue;
     const V ankle=links[b+2].at(rest);const Link neutral=links[b+2];
     auto contact=[&](){
       float heel=1e6f,toe=1e6f,all=1e6f;
       for(unsigned ix:auditShoe[who][lod][k]){
         const auto&v=m.v[ix];V pt{};
         for(int n=0;n<4&&v.weight[n];n++)pt=pt+links[v.joint[n]].at(v.p)*(v.weight[n]/255.f);
         const V q=origin+axis(pt);const float clear=q.y-auditFloor(q);
         all=std::min(all,clear);
         if(v.p.z<rest.z)heel=std::min(heel,clear);else toe=std::min(toe,clear);
       }
       return std::array<float,3>{all,heel,toe};
     };
     const auto ref=contact();if(ref[1]>1.f||ref[2]>1.f)continue;
     const float refScore=fabsf(ref[1])+fabsf(ref[2]);
     float score=refScore,minErr=fabsf(ref[0]);Link selected=neutral;float chosen=0;
     // Small reversible shoe pitch; no alteration to leg segment lengths,
     // rendered ankle, upper body, camera, collision or gameplay state.
     // Stateless presentation cap bounds every consecutive pitch step,
     // even when different actor/LOD draws are interleaved or a frame is
     // regenerated. Fade inside the near-contact interval; no stateful
     // render-order dependence and no effect on simulation or ankle.
     const bool smooth=getenv("TEEF_MOTION_SMOOTH")!=nullptr;
     auto ease=[](float x){x=clamp(x,0.f,1.f);return x*x*(3.f-2.f*x);};
     const float cap=.0261799f*ease((prePitch-.0015f)/.004f)*ease((.025f-prePitch)/.008f);
     const std::array<float,4> choices=smooth
       ?std::array<float,4>{-cap*.5f,cap*.5f,-cap,cap}
       :std::array<float,4>{-.0523599f,.0523599f,-.1047198f,.1047198f};
     for(float angle:choices){
       const Quat q=Quat::spin(V{1,0,0},angle);links[b+2]={q,ankle-q.apply(rest)};
       auto c=contact();float cost=fabsf(c[1])+fabsf(c[2]);
       if(c[0]>=-.0015f&&fabsf(c[0])+1e-6f<minErr&&cost+1e-6f<score&&
          fabsf(c[1])<=fabsf(ref[1])+.002f&&fabsf(c[2])<=fabsf(ref[2])+.002f){
          score=cost;minErr=fabsf(c[0]);selected=links[b+2];chosen=angle;
       }
     }
     links[b+2]=selected;
     if(auditMode)printf("PITCH,%d,%d,%u,%d,%.7f,%.7f,%.7f,%.7f\n",auditTick,auditActor,who,k,prePitch,minErr,chosen,refScore-score);
   }
 }
#ifdef RUGID_WALK_QA
 if(natural){
  turnActualLinks=links;resolvedNativePose=pose;
  for(int si=0;si<2;si++){int j=1+si*21,k=S[j].a.x<0?0:1;
   for(int leg=0;leg<2;leg++){int b=j+leg*3;
    V a=links[b].at(S[b].a),m=links[b].at(S[b+1].a),e=links[b+1].at(S[b+2].a);
    if(leg)kneeActual[k]={origin+axis(a),origin+axis(m),origin+axis(e)};
    walkAudit.maxLengthError=std::max(walkAudit.maxLengthError,double(fabsf((m-a).length()-(S[b+1].a-S[b].a).length())));
    walkAudit.maxLengthError=std::max(walkAudit.maxLengthError,double(fabsf((e-m).length()-(S[b+2].a-S[b+1].a).length())));walkAudit.lengthChecks+=2;
    V endpoint=origin+axis(links[b+2].at(S[b+2].a)),want=leg?pose.legs[k][2]:pose.arms[k][2];
    if(leg){walkAudit.maxFootError=std::max(walkAudit.maxFootError,double((endpoint-want).length()));walkAudit.feet++;}
    else{walkAudit.maxWristError=std::max(walkAudit.maxWristError,double((endpoint-want).length()));walkAudit.wrists++;walkAudit.maxShoulderError=std::max(walkAudit.maxShoulderError,double((origin+axis(a)-pose.arms[k][0]).length()));}
   }
  }
  walkAudit.headPoint=origin+axis(upperAt(V{0,pose.headPivotY+.15f,.085f}));
 }
#endif
 struct P {V p,n;float optical=1,crease=0;};std::vector<P> pts;
 const auto* injury=pose.tissue;const bool damaged=injury&&injury->live();
 const bool topologyNear=damaged&&dist<3.8f&&lod==0&&seam::enabled;
 // Reserve bounded spare vertices only when this actor can actually render
 // a seam. No reallocating/doubling the full skinned vertex array.
 pts.reserve(m.v.size()+(topologyNear?5*seam::maxVertices:0));
 V worldKey=V{-.45f,.76f,-.45f}.normal();
 auto*shoeTags=natural&&pose.rollingShoe?&shoeCache().tag[who][lod]:nullptr;size_t vertexIndex=0;
 for(auto &v:m.v){
   V point{},norm{};for(int k=0;k<4&&v.weight[k];k++){float wt=v.weight[k]/255.f;const auto&l=links[v.joint[k]];if(natural&&v.joint[k]==0){point=point+upperAt(v.p)*wt;norm=norm+upperN(v.p,v.n)*wt;}else{point=point+l.at(v.p)*wt;norm=norm+l.q.apply(v.n)*wt;}}
   // Treat footwear as rigid cupped shoes, not lower-leg skin: native geometry,
   // UVs, bindings on every non-shoe vertex and the opt-out are untouched.
   unsigned shoe=shoeTags?(*shoeTags)[vertexIndex]:0;++vertexIndex;
   if(shoe){point=links[shoe].at(v.p);norm=links[shoe].q.apply(v.n);}
   float optical=1.f,crease=0;
   if(damaged){
     // The approved mesh's dominant rig link assigns the broad game zone.
     // Use a rest-space band, stable across frames/LOD, to render a non-graphic
     // opaque surface split/crease. No exposed interior, new anatomy or blood.
     using namespace texmat::tissue;
     unsigned dominant=0;for(unsigned j=1;j<4;j++)if(v.weight[j]>v.weight[dominant])dominant=j;
     Zone z=fromJoint(v.joint[dominant]);
     const unsigned sx=unsigned(int(floorf(v.p.x*40.f)))>>(unsigned(lod)),sy=unsigned(int(floorf((v.p.y+v.p.z)*40.f)))>>(unsigned(lod));
     optical=injury->optical(z)*injury->cookedResponse(z,sx,sy,unsigned(lod));
     if(injury->split(z)){
       const float phase=v.p.y*25.f+v.p.x*19.f+v.p.z*7.f;
       const float bound=.25f+materials[Skin].roughness*.28f;
       const float band=std::max(0.f,1.f-fabsf(sinf(phase))/bound);
       crease=injury->crease(z)*band;
       // Real display-mesh deformation: opaque shallow paired crease edges;
       // topology remains continuous underneath, never exposes tissue.
       point=point-norm.normal()*(.003f*crease);
     }
   }
   pts.push_back({origin+axis(point),axis(norm).normal(),optical,crease});
#ifdef RUGID_WALK_QA
 if((pose.workTask||pose.ladderTask)&&taskSurfaceAudit)taskSurfaceAudit->push_back(pts.back().p);
 if(natural){auto q=pts.back().p;walkAudit.vertices++;if(!std::isfinite(q.x)||!std::isfinite(q.y)||!std::isfinite(q.z))walkAudit.nonfinite++;
 if(v.p.y>pose.headPivotY+.10f&&v.joint[0]==0)walkAudit.headVertices++;
 }
#endif

 }
#ifdef RUGID_WALK_QA
 if(natural&&contactAuditOnly){auditBuildShoe();for(int k=0;k<2;k++){emittedShoe[k].clear();for(auto i:auditShoe[who][lod][k])emittedShoe[k].push_back(pts[i].p);}return;}
#endif
 if(auditMode){
  auditBuildShoe();
  for(int si=0;si<2;si++){int j=1+si*21;int k=S[j].a.x<0?0:1;
    V hand=origin+axis(links[j+2].at(S[j+2].a)),foot=origin+axis(links[j+5].at(S[j+5].a));
    V ht=pose.arms[k][2],ft=pose.legs[k][2];
    float minSole=1e6f;
    for(unsigned idx:auditShoe[who][lod][k]){V q=pts[idx].p;minSole=std::min(minSole,q.y-auditFloor(q));}
    printf("POSE,%d,%d,%d,%d,%.6f,%d,%d,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%.7f,%zu\n",auditTick,auditActor,who,auditMove,auditPhase,k,int(flatFeet),pose.root.x,pose.root.y,pose.root.z,ht.x,ht.y,ht.z,ft.x,ft.y,ft.z,hand.x,hand.y,hand.z,foot.x,foot.y,foot.z,ft.y-auditFloor(ft)-.104f,foot.y-auditFloor(foot)-.104f,minSole,auditShoe[who][lod][k].size());
  }
  return;
 }
 auto light=[&](uint32_t idx,const Material&mat,unsigned displayedIndex){
 const auto&v=m.v[idx];const auto&pt=pts[displayedIndex];V n=pt.n;const V eye=(f.eye-pt.p).normal();float day=clamp(n.dot(worldKey)*.49f+.53f),sky=clamp(n.y*.43f+.53f),rim=sq(1.f-clamp(n.dot(eye)));
 float em=clamp(pose.exposure,.68f,1.25f);
 V col=mul(mat.tint,V{.38f+day*.52f+sky*.15f,.43f+day*.45f+sky*.16f,.51f+day*.39f+sky*.14f})*em+V{5,9,13}*rim;
 if(damaged){
   const bool outer=mat.name.find(".skin")!=std::string::npos||mat.name.find(".outfit")!=std::string::npos||mat.name.find(".joggers")!=std::string::npos;
   if(outer)col=col*(pt.optical*(1.f-.58f*pt.crease));
 }
 return Point{f.camera(pt.p),v.u,v.v,col};
 };
 std::array<seam::Patch,5> patches{};
 unsigned activeSeams=0;
 // Precomputed LOD0 seam topology, only when visible near the observer.
 // A state transition changes actual indexed display topology; no physics
 // contact surface changes and no hidden biological structure is revealed.
 if(topologyNear){
   for(unsigned z=0;z<5;z++){
     if(!injury->split(texmat::tissue::Zone(z)))continue;
     auto patch=seam::admit(p,seam::plans[who][z],z,unsigned(pts.size()));
     if(!patch.ready())continue;
     V centre{};for(unsigned j=0;j<patch.vertices;j++)centre=centre+pts[patch.source[j]].p;
     centre=centre/float(patch.vertices);
     // Duplicate all patch vertices, preserving UV, normal and skin state.
     // Draw a consistently separated material panel inside the original
     // outline, with no flap or tissue volume. The seam is an art effect.
     for(unsigned j=0;j<patch.vertices;j++){
       auto pt=pts[patch.source[j]];
       pt.p=pt.p+(centre-pt.p)*.18f+pt.n*.0025f;
       pts.push_back(pt);
     }
     patches[activeSeams++]=patch;
     ++seam::displayedPatches;seam::displayedFaces+=patch.plan->count;seam::displayedVertices+=patch.vertices;
   }
 }
 for(unsigned fi=0;fi<m.f.size();fi++){
   const auto&face=m.f[fi];const auto&mat=p.mats[face.mat];
   const int tex=mat.n?TEX+int(who)*128+face.mat:Frame::SOLID;
   const int drawTex=f.humanTexmatActive()?TEX+int(who)*128+face.mat:tex;
   seam::Patch* special=nullptr;
   for(unsigned j=0;j<activeSeams;j++){auto&q=patches[j];if(q.cursor<q.plan->count&&q.plan->face[q.cursor]==fi){special=&q;break;}}
   auto submitCaster=[&](unsigned a,unsigned b,unsigned c,int texture){
     if(!f.meshCollect)return;
     unsigned idx[3]={a,b,c};teef_meshlight::Triangle tri{};tri.tex=texture;
     for(int k=0;k<3;k++){auto&v=m.v[face.i[k]];tri.c[k]={pts[idx[k]].p,v.u,v.v};}
     f.meshLight.submit(tri);
   };
   if(!special){submitCaster(face.i[0],face.i[1],face.i[2],tex);f.tri(light(face.i[0],mat,face.i[0]),light(face.i[1],mat,face.i[1]),light(face.i[2],mat,face.i[2]),drawTex);continue;}
   // Opaque, entirely fictional neutral backing; retain outer silhouette,
   // and avoid rendering a graphic or anatomically meaningful opening.
   auto backing=[&](unsigned idx){const auto&pt=pts[idx];return Point{f.camera(pt.p-pt.n*.0005f),0,0,{67,72,82}};};
   if(f.meshCollect){teef_meshlight::Triangle tri{};tri.tex=Frame::SOLID;for(int k=0;k<3;k++){auto&pt=pts[face.i[k]];tri.c[k]={pt.p-pt.n*.0005f,0,0};}f.meshLight.submit(tri);}
   f.tri(backing(face.i[0]),backing(face.i[1]),backing(face.i[2]),Frame::SOLID);
   const auto&dst=special->index[special->cursor++];submitCaster(dst[0],dst[1],dst[2],tex);
   f.tri(light(face.i[0],mat,dst[0]),light(face.i[1],mat,dst[1]),light(face.i[2],mat,dst[2]),drawTex);
 }
 ++submissions[who];drawnTris[who]+=m.f.size();for(unsigned j=0;j<activeSeams;j++)drawnTris[who]+=patches[j].plan->count;
 if(natural&&pose.workTask){
  const V c=pose.workCentre,x=pose.workRight*pose.workHalf.x,y=Y*pose.workHalf.y,z=pose.workForward*pose.workHalf.z;
  f.box(c,x,y,z,{152,113,76});V u=pose.workRight*.018f,h=Y*.0009f;
  f.face(c+y-u-z+h,c+y+u-z+h,c+y+u+z+h,c+y-u+z+h,{209,182,125});
  V e=c+z+pose.workForward*.0009f-Y*.008f,t=pose.workRight*.042f,v=Y*.021f;
  f.face(e-t-v,e+t-v,e+t+v,e-t+v,{223,223,207});
 }
 if(natural&&pose.payloadMass>0){
  // Rigid illustrative parcel carried with the common two-handle pose.
  // Not an inventory/grasp, contact-force or material-qualification claim.
  V c=pose.carryCentre,x=pose.right*pose.carryHalf.x,y=Y*pose.carryHalf.y,z=pose.forward*pose.carryHalf.z;
  f.box(c,x,y,z,{164,119,73});
  V top=c+y+Y*.0008f,t=pose.right*.023f;
  f.face(top-t-z,top+t-z,top+t+z,top-t+z,{193,166,116});
  // A small neutral paper shipping label, without fake brand or text.
  V q=c+z+pose.forward*.0008f+Y*.025f,dx=pose.right*.060f,dy=Y*.038f;
  f.face(q-dx-dy,q+dx-dy,q+dx+dy,q-dx+dy,{226,221,204});
 }

}
}

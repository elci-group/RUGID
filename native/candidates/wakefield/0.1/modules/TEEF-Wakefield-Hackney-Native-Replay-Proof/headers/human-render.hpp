#pragma once
#include "human-pose.hpp"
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
struct RigResult {
 std::array<Link,43> links{}; V origin{},r{},up{},fw{};
 V gripCentre[2]{},wrist[2]{},requestedWrist[2]{},shoulder[2]{},elbow[2]{};
 V at(V p)const{return origin+r*p.x+up*p.y+fw*p.z;}
 V axis(V p)const{return r*p.x+up*p.y+fw*p.z;}
};
inline RigResult rig(const Person&p,const teef_char::BodyPose&pose,bool flatFeet=false){
 auto&S=p.seg; RigResult result;auto&links=result.links;
 V r=pose.right.normal(),up=(pose.ridingHands?(pose.chest-pose.pelvis).normal():pose.up.normal()),fw=pose.forward.normal();r=(r-up*up.dot(r)).normal();fw=(fw-r*r.dot(fw)-up*up.dot(fw)).normal();
 // THUM +Z is forward; bank -X is anatomical right. The old -det basis
 // mirrors anatomy. In riding mode use proper right-handed basis and select
 // target index by anatomical side rather than bank-coordinate sign.
 if(pose.ridingHands)r=r*-1.f;
 float hipY=.5f*(S[4].a.y+S[25].a.y);
 V pelvis=pose.pelvis;
 auto preservePlantedFeet=[&]{
   if(!pose.ridingHands)return;
   float lower=0;
   for(int k=0;k<2;k++){
     float planted=clamp(pose.planted[k]);if(planted<=.001f)continue;
     int j=k?4:25;
     V hip=S[j].a,relative=r*hip.x+up*(hip.y-hipY)+fw*hip.z;
     V d=pelvis+relative-pose.legs[k][2];
     float reach=(S[j+1].a-hip).length()+(S[j+2].a-S[j+1].a).length()-.003f;
     float span=d.span();if(span>=reach)continue;
     float required=max(0.f,d.y-sqrtf(max(0.f,reach*reach-span*span)));
     lower=max(lower,required*planted);
   }
   // Mount-only anatomical compression; never move the actual bike or seated pelvis.
   pelvis=pelvis-Y*min(lower,max(0.f,.18f-(pose.pelvis.y-pelvis.y)));
 };
 preservePlantedFeet();
 if(pose.ridingHands){
   // Solve reachable contact around the pelvis, not by stretching arm
   // segments or translating the saddle. At most 25 degrees additional
   // torso orientation; applied in one coherent frame to all skin links.
   float totalRotation=0;
   for(int sweep=0;sweep<24;sweep++){
     bool moved=false;
     for(int k=0;k<2;k++){
       float weight=clamp(pose.gripWeight[k]);if(weight<.995f)continue;
       int b=k?1:22;V a=S[b].a;V relative=r*a.x+up*(a.y-hipY)+fw*a.z;
       V wanted=pose.grip[k]-pose.gripForward*((S[b+2].b-S[b+2].a).length()*pose.gripFraction)+pose.gripUp*pose.gripDepth;
       V diff=wanted-(pelvis+relative);float d=diff.length();
       float reach=(S[b+1].a-a).length()+(S[b+2].a-S[b+1].a).length()-.003f;
       if(d<=reach)continue;
       V rot=cross(relative,diff/d);float lever=rot.length();if(lever<.01f)continue;
       float amount=min(.055f,min(.43f-totalRotation,(d-reach)/lever*.85f));
       if(amount<=.00001f)continue;
       auto correction=Quat::spin(rot/lever,amount);
       r=correction.apply(r);up=correction.apply(up);fw=correction.apply(fw);
       totalRotation+=amount;moved=true;preservePlantedFeet();
     }
     if(!moved)break;
   }
 }
 result.r=r;result.up=up;result.fw=fw;
 auto axis=[&](V v){return r*v.x+up*v.y+fw*v.z;};
 // Anchor real segment lengths; never scale anatomy to a fixed animation skeleton.
 V pitch=pose.pelvis-pose.root;float py=pitch.dot(up);
 V origin=pelvis-up*hipY;
 if(!flatFeet&&py>.60f&&py<1.15f){float delta=(hipY-.89f);origin=origin+up*delta;}
 result.origin=origin;
 auto iv=[&](V v){return V{v.dot(r),v.dot(up),v.dot(fw)};};
 auto inv=[&](V v){return iv(v-origin);};
 for(int si=0;si<2;si++){int j=1+si*21;float sign=S[j].a.x<0?-1:1;int k=pose.ridingHands?(sign<0?1:0):(sign<0?0:1);
  for(int leg=0;leg<2;leg++){
   int b=j+leg*3;const V*target=leg?pose.legs[k]:pose.arms[k];
   V a=S[b].a,restElbow=S[b+1].a,wrist=S[b+2].a;
   // Transfer offsets, not idealised absolute skeleton lengths, around each master shoulder/hip.
   V end=leg?inv(target[2]):a+V{(target[2]-target[0]).dot(r),(target[2]-target[0]).dot(up),(target[2]-target[0]).dot(fw)};
   V hint=a+V{(target[1]-target[0]).dot(r),(target[1]-target[0]).dot(up),(target[1]-target[0]).dot(fw)};
   int finger0=j+6;
   float gripW=leg||!pose.ridingHands?0.f:clamp(pose.gripWeight[k]);
   V restLong=(S[b+2].b-wrist).normal();
   V restAcross=S[finger0+3].a-S[finger0+12].a;
   restAcross=(restAcross-restLong*restAcross.dot(restLong)).normal();
   V restPalm=cross(restLong,restAcross).normal()*sign;
   V gripAim=iv(pose.gripForward).normal();
   V gripAcross=iv(pose.gripAxis*(k==0?1.f:-1.f));gripAcross=(gripAcross-gripAim*gripAcross.dot(gripAim)).normal();
   // Knuckles align the bar, fingers reach forward; thumb points inward.
   auto gripQ=Quat::arc(restLong,gripAim);
   if(gripW>.00001f){
     const V from=gripQ.apply(restAcross);
     float angle=atan2f(gripAim.dot(cross(from,gripAcross)),clamp(from.dot(gripAcross),-1.f,1.f));
     gripQ=gripQ.then(Quat::spin(gripAim,angle));
   }
   V restGrip=wrist+restLong*((S[b+2].b-wrist).length()*pose.gripFraction)+restPalm*pose.gripDepth;
   if(gripW>0){
     V contactWrist=inv(pose.grip[k])-gripQ.apply(restGrip-wrist);
     // Blend into authoritative absolute grip as mount contact locks.
     end=end+(contactWrist-end)*gripW;
   }
   if(!leg){result.requestedWrist[k]=result.at(end);result.shoulder[k]=result.at(a);}
   V mid=ik(a,end,hint,(restElbow-a).length(),(wrist-restElbow).length());
   if(!leg){result.wrist[k]=result.at(end);result.elbow[k]=result.at(mid);}
   links[b]=attach(a,restElbow,a,mid); links[b+1]=attach(restElbow,wrist,mid,end);
   V restDir=S[b+2].b-wrist;
   if(leg){Quat q{};links[b+2]={q,end-wrist};}
   else{
    V fore=(end-mid).normal();float guard=clamp(pose.handGuard);
    V handAim=(fore*(1.f-.28f*guard)+V{-.12f*sign,.16f,.34f}*guard).normal();
    auto q=Quat::arc(restDir,handAim);
    // Define palm roll explicitly: back of wrist faces out in guard, no inside-out palms.
    V axisAcross=S[finger0+3].a-S[finger0+12].a;
    V orient=q.apply(axisAcross);orient=(orient-handAim*orient.dot(handAim)).normal();
    V desired={-.25f*sign,.84f,.22f};desired=(desired-handAim*desired.dot(handAim)).normal();
    if(guard>.01f&&desired.length()>.1f){float ang=atan2f(handAim.dot(cross(orient,desired)),clamp(orient.dot(desired),-1.f,1.f));q=q.then(Quat::spin(handAim,guard*ang));}
    if(gripW>0){
     // normalized shortest-path quaternion blend; grip orientation is exact at lock.
     if(q.w*gripQ.w+q.v.dot(gripQ.v)<0){gripQ.w=-gripQ.w;gripQ.v=gripQ.v*-1.f;}
     q={q.w+(gripQ.w-q.w)*gripW,q.v+(gripQ.v-q.v)*gripW};
     float qn=sqrtf(q.w*q.w+q.v.dot(q.v));q.w/=qn;q.v=q.v/qn;
    }
    links[b+2]={q,end-q.apply(wrist)};
    result.gripCentre[k]=result.at(links[b+2].at(restGrip));
    V digitAxis=axisAcross.normal();V initial=(S[finger0+3].b-S[finger0+3].a).normal();
    V flex=cross(digitAxis,initial).normal();
    V palm=(S[finger0].a-S[finger0+6].a).normal(); // bend towards palm side; MH palms face torso in A pose
    V inward=gripW>0?restPalm:V{-sign,.03f,0};if(flex.dot(inward)<0)digitAxis=digitAxis*-1.f;
    for(int d=0;d<5;d++){Link parent=links[b+2];for(int k2=0;k2<3;k2++){int n=finger0+3*d+k2;V ax=d==0?(digitAxis+initial*(.62f*sign)).normal():digitAxis;
      float ang=mix(clamp(pose.handClose)*(d==0?.40f:k2==2?.77f:1.03f),(d==0?.50f:k2==0?1.05f:k2==1?1.38f:.95f)*pose.gripCurl,gripW); auto nq=Quat::spin(ax,ang).then(parent.q);
      V np=parent.at(S[n].a);links[n]={nq,np-nq.apply(S[n].a)};parent=links[n];}}
   }
  }
 }
 return result;
}
inline V gripSurface(const teef_char::BodyPose&pose,const Vertex&v,V point){
 if(!pose.ridingHands)return point;
 unsigned w[2]={};for(int k=0;k<4;k++){
   int j=v.joint[k];if(j==3||(j>=7&&j<=21))w[1]+=v.weight[k];
   else if(j==24||(j>=28&&j<=42))w[0]+=v.weight[k];
 }
 int i=w[1]>w[0]?1:0;if(w[i]<128||pose.gripWeight[i]<=.8f)return point;
 V centre=(pose.grip[0]+pose.grip[1])*.5f,axis=pose.gripAxis;
 V d=point-centre;float along=d.dot(axis);
 if(fabsf(along)>pose.gripHalfSpan)return point;
 V radial=d-axis*along;float radius=radial.length(),target=pose.gripRadius+.0006f;
 if(radius>=target)return point;
 // Preserve all bones/weights, relieve only skinned soft tissue penetrating the
 // cylindrical handlebar. Correction capped at 2mm per vertex, with continuous joint-weight and mount ramps.
 V direction=radius>.00005f?radial/radius:pose.gripUp;
 return point+direction*(min(.002f,target-radius)*clamp((pose.gripWeight[i]-.8f)*5.f)*clamp((float(w[i])-128.f)/72.f));
}
inline V skinnedPoint(const RigResult&a,const Vertex&v){
 V p{};for(int k=0;k<4&&v.weight[k];k++)p=p+a.links[v.joint[k]].at(v.p)*(v.weight[k]/255.f);
 return a.at(p);
}
inline V contactPoint(const RigResult&a,const teef_char::BodyPose&pose,const Vertex&v){return gripSurface(pose,v,skinnedPoint(a,v));}
inline void draw(Frame&f,const teef_char::BodyPose&pose,unsigned who,bool flatFeet=false){
 if(!load())return;
 who%=10;Person&p=population[who];float dist=(f.eye-pose.root).length();
 int lod=dist<10.5f?0:dist<31?1:2;Lod&m=p.lod[lod];
 auto a=rig(p,pose,flatFeet);const auto&links=a.links;
 auto axis=[&](V v){return a.axis(v);};V origin=a.origin;
 struct P {V p,n;};std::vector<P> pts;pts.reserve(m.v.size());
 V worldKey=V{-.45f,.76f,-.45f}.normal();
 for(auto &v:m.v){V point{},norm{};for(int k=0;k<4&&v.weight[k];k++){float wt=v.weight[k]/255.f;const auto&l=links[v.joint[k]];point=point+l.at(v.p)*wt;norm=norm+l.q.apply(v.n)*wt;}pts.push_back({gripSurface(pose,v,origin+axis(point)),axis(norm).normal()});}
 auto light=[&](uint32_t idx,const Material&mat){
 const auto&v=m.v[idx];const auto&pt=pts[idx];V n=pt.n;const V eye=(f.eye-pt.p).normal();float day=clamp(n.dot(worldKey)*.49f+.53f),sky=clamp(n.y*.43f+.53f),rim=sq(1.f-clamp(n.dot(eye)));
 float em=clamp(pose.exposure,.68f,1.25f);
 V col=mul(mat.tint,V{.38f+day*.52f+sky*.15f,.43f+day*.45f+sky*.16f,.51f+day*.39f+sky*.14f})*em+V{5,9,13}*rim;
 return Point{f.camera(pt.p),v.u,v.v,col};
 };
 for(auto&face:m.f){const auto&mat=p.mats[face.mat];f.tri(light(face.i[0],mat),light(face.i[1],mat),light(face.i[2],mat),mat.n?TEX+int(who)*128+face.mat:Frame::SOLID);}
 ++submissions[who];drawnTris[who]+=m.f.size();
}
}

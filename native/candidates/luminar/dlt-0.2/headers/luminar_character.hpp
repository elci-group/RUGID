#pragma once
#include "luminar.hpp"
// First-order, articulated ground shadow. Scene light and skin/cloth are
// independent of these fixed-size masks. This is not a replay/decal artwork.
namespace teef_luminar {
struct CastSource {
 V p{};
 float energy=0,radius=0;
 int id=-1; // Packed lamp index, or unique negative IDs for moving sources.
};
struct CasterEvidence {
 unsigned submissions=0, masks=0, tests=0, blocked=0, projected=0, rejects=0;
};
class CharacterShadows {
public:
 static constexpr int slots=3, side=72, maxCapsules=17, maxLampTests=96;
 static constexpr float maximumThrow=6.4f;
 struct Mask {
   std::array<uint8_t,side*side> pixel{};
   float x0=0,z0=0,step=0,strength=0;
   int w=0,h=0;
   V emitter{};
   int sourceId=-1;
   float lit(float x,float z)const{
     const float u=(x-x0)/step,v=(z-z0)/step;
     if(u<0||v<0||u>=w-1||v>=h-1)return 0;
     const int a=int(u),b=int(v),row=b*side+a;
     return mix(mix(pixel[row],pixel[row+1],u-a),
                mix(pixel[row+side],pixel[row+side+1],u-a),v-b)*(strength/255.f);
   }
 };
 CasterEvidence evidence;
 int count()const{return used;}
 const Mask& mask(int i)const{return bank[i];}
 void clear(){used=0;evidence={};}
 float opacity(float x,float z)const{
   float shade=0;
   for(int i=0;i<used;i++){
     const Mask&m=bank[i];
     if(x<m.x0||z<m.z0||x>=m.x0+(m.w-1)*m.step||z>=m.z0+(m.h-1)*m.step)continue;
     shade=max(shade,m.lit(x,z));
   }
   return shade;
 }
 static CastSource source(const Park&w,V root,V chest,V head,CastSource live={}){
   CastSource pick;
   float best=0;
   auto admit=[&](CastSource a){
     const float planar=(a.p-root).span();
     if(a.energy<=.018f||a.radius<=0||a.p.y-head.y<.65f||planar>=a.radius||
        planar>17.f||shadow(w,chest,a.p))return;
     const float score=a.energy/(1+.022f*planar);
     if(score<=best)return;
     best=score;pick=a;
   };
   admit(live);
   constexpr int search=19;
   int inspected=0;
   for(int z=max(0,int((root.z-search)/32));z<=min(MH/32-1,int((root.z+search)/32));z++)
    for(int x=max(0,int((root.x-search)/32));x<=min(MW/32-1,int((root.x+search)/32));x++)
     for(int idx:w.bins[z*(MW/32)+x]){
       const Prop&p=w.props[idx];
       if(p.k!=1)continue;
       const auto light=Projection::parse(w,p);
       const float energy=light.incident(root+Y*.12f);
       if(energy<=.018f)continue;
       if(++inspected>maxLampTests)return pick;
       admit({light.source,energy,light.radius,idx});
     }
   return pick;
 }
 template<typename Pose> bool submit(const Park&w,const Pose&p,CastSource live={}){
   return stamp(w,p,source(w,p.root,p.chest,p.neck+p.up*.12f,live));
 }
 // Explicitly admitted source path shared with tests and non-street emitters.
 // A caller still cannot force a shadow when a wall blocks caster or receiver.
 template<typename Pose> bool stamp(const Park&w,const Pose&p,CastSource a){
   evidence.submissions++;
   if(used>=slots||a.energy<=.018f||a.radius<=0.f||a.p.y<p.neck.y+.6f||
      shadow(w,p.chest,a.p)){evidence.rejects++;return false;}
   std::array<Capsule,maxCapsules> projected;
   int n=0;
   const float bulk=clamp(p.breadth,.85f,1.22f);
   const float leg=clamp(p.legBuild,.84f,1.25f);
   auto add=[&](V x,V y,float rx,float ry){
     if(n>=int(projected.size()))return;
     Disc first{},second{};
     if(!project(w,p.root,a.p,x,rx,first)||!project(w,p.root,a.p,y,ry,second))return;
     projected[n++]={first,second};evidence.projected++;
   };
   add(p.pelvis,p.chest,.182f*bulk,.203f*bulk);
   add(p.chest,p.neck,.165f*bulk,.073f);
   add(p.neck,p.neck+p.up*.175f,.085f,.106f);
   for(int k=0;k<2;k++){
     const V *h=p.arms[k],*f=p.legs[k];
     add(h[0],h[1],.082f*bulk,.059f);
     add(h[1],h[2],.062f,.044f);
     add(h[2],h[2]+(h[2]-h[1]).normal()*.086f,.050f,.036f);
     add(f[0],f[1],.108f*leg,.085f*leg);
     add(f[1],f[2],.080f*leg,.060f);
     add(f[2]-p.up*.026f,f[2]+p.forward*.134f-p.up*.035f,.061f,.059f);
   }
   if(n<4){evidence.rejects++;return false;}
   Mask& m=bank[used];
   float minx=1e8f,minz=minx,maxx=-minx,maxz=maxx;
   for(int i=0;i<n;i++)for(auto d:{projected[i].a,projected[i].b}){
     minx=min(minx,d.x-d.r);maxx=max(maxx,d.x+d.r);
     minz=min(minz,d.z-d.r);maxz=max(maxz,d.z+d.r);
   }
   m.step=max(.065f,max(maxx-minx,maxz-minz)/(side-4.f));
   m.x0=minx-m.step;m.z0=minz-m.step;
   m.w=min(side,int(ceilf((maxx-m.x0)/m.step))+2);
   m.h=min(side,int(ceilf((maxz-m.z0)/m.step))+2);
   m.pixel.fill(0);
   m.strength=clamp(.17f+a.energy*1.16f,.19f,.64f);
   m.emitter=a.p;m.sourceId=a.id;
   // Union compositor: overlapping hands/torso never darken the receiver twice.
   for(int i=0;i<n;i++){
     const Capsule&c=projected[i];
     const auto s=c.a,e=c.b;
     const float dx=e.x-s.x,dz=e.z-s.z,ll=dx*dx+dz*dz;
     const int x0=max(0,int(floorf((min(s.x-s.r,e.x-e.r)-m.x0)/m.step)));
     const int z0=max(0,int(floorf((min(s.z-s.r,e.z-e.r)-m.z0)/m.step)));
     const int x1=min(m.w-1,int(ceilf((max(s.x+s.r,e.x+e.r)-m.x0)/m.step)));
     const int z1=min(m.h-1,int(ceilf((max(s.z+s.r,e.z+e.r)-m.z0)/m.step)));
     for(int z=z0;z<=z1;z++)for(int x=x0;x<=x1;x++){
       const float qx=m.x0+x*m.step-s.x,qz=m.z0+z*m.step-s.z;
       const float t=ll>1e-6f?clamp((dx*qx+dz*qz)/ll):.5f;
       const float rad=mix(s.r,e.r,t),d=(qx-dx*t)*(qx-dx*t)+(qz-dz*t)*(qz-dz*t);
       if(d>=rad*rad)continue;
       const float edge=max(.035f,rad*.22f);
       const float pen=clamp((rad-sqrtf(d))/edge);
       const int dark=int(pen*pen*(3-2*pen)*255+.5f);
       m.pixel[z*side+x]=uint8_t(max(int(m.pixel[z*side+x]),dark));
     }
   }
   bool visible=false;
   for(int z=0;z<m.h;z++)for(int x=0;x<m.w;x++){
     uint8_t&v=m.pixel[z*side+x];
     if(!v)continue;
     const float rx=m.x0+x*m.step,rz=m.z0+z*m.step;
     const V receiver{rx,w.base(rx,rz)+.065f,rz};
     evidence.tests++;
     if(rx<0||rx>=MW||rz<0||rz>=MH||w.solid[cell(receiver)]==1||
        w.mat(rx,rz)==6||(receiver-a.p).span()>=a.radius||shadow(w,receiver,a.p)){
       v=0;evidence.blocked++;
     }else visible=true;
   }
   if(!visible){evidence.rejects++;return false;}
   used++;evidence.masks++;
   return true;
 }
private:
 struct Disc{float x,z,r;};
 struct Capsule{Disc a,b;};
 std::array<Mask,slots> bank{};
 int used=0;
 static bool project(const Park&w,V root,V light,V at,float radius,Disc&out){
   const V ray=(at-light);
   if(ray.y>-.19f)return false;
   const float slide=ray.span();
   const float limit=min(4.f,1.f+maximumThrow/max(.10f,slide));
   float lo=1.f;
   auto delta=[&](float lambda){
     const V q=light+ray*lambda;return q.y-w.base(q.x,q.z);
   };
   // Subdivision selects the first packed receiver crossing, not simply a
   // projection onto a single flat Y plane. Terrain is sampled in world UV.
   float hit=1.f;
   if(delta(lo)>.012f){
      bool found=false;
      for(int i=1;i<=13;i++){
         const float hi=mix(1.f,limit,i/13.f);
         if(delta(hi)<=0){
            float upper=hi;
            for(int j=0;j<5;j++){
               const float mid=.5f*(lo+upper);
               if(delta(mid)>0)lo=mid;else upper=mid;
            }
            hit=.5f*(lo+upper);found=true;break;
         }
         lo=hi;
      }
      if(!found)return false;
   }
   const V p=light+ray*hit;
   if((p-root).span()>maximumThrow)return false;
   const float penumbra=.032f+clamp((at.y-root.y)*.038f,0,.075f);
   out={p.x,p.z,min(.48f,radius*hit+penumbra)};
   return true;
 }
};
static_assert(sizeof(CharacterShadows)<17*1024,"Articulated shadow mask budget exceeded");
// Dependent member lookup keeps this header usable before Frame is complete.
template<typename FrameLike,typename Pose> inline bool submitCharacterShadow(FrameLike&f,const Pose&p,CastSource live={}){
 return f.useLuminar&&f.useCharacterShadows&&f.characterShadows.submit(f.w,p,live);
}
}

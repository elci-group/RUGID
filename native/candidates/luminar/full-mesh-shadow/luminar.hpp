#pragma once
// LUMINAR static first-order projection. Included after Park (render.hpp).
#include <array>
#include <memory>
#include <new>
namespace teef_luminar {

struct Projection {
 V source;
 float radius; // Horizontal support; cone also requires downward emission.
 static Projection parse(const Park& w,const Prop& p){
   const V arm=dir(p.angle)*.7f;
   const V origin=w.ground(p.pos())+Y*(p.h-.12f)+arm;
   return {origin,19.f};
 }
 float incident(V p) const{
   V l=source-p;
   const float r=l.x*l.x+l.z*l.z, edge=1-r/(radius*radius);
   if(l.y<=0||edge<=0)return 0;
   // Continuous wide area-lamp spread, no light behind or above the emitter.
   const float cosSq=l.y*l.y/(l.y*l.y+r);
   const float spread=.77f+.23f*clamp((cosSq-.036f)*5.f);
   return clamp(39.f/(l.y*l.y+r*.96f+1))*edge*spread;
 }
};

struct Evidence {
 unsigned tiles=0;
 unsigned refused=0;
 uint64_t candidates=0, rays=0, blocked=0, hits=0;
};
struct Light {
 float incident=0, blocked=0;
 V moment{}; // Visible-light first moment, retained for view-dependent composition.
 float transmission()const {
   return incident>0?clamp(1-blocked/incident):1;
 }
 float direct()const {return incident*transmission();}
 void add(const Projection& lamp,V at,bool occluded,float incoming){
   incident+=incoming;
   if(occluded) blocked+=incoming;
   else moment=moment+(lamp.source-at).normal()*incoming;
 }
};
inline Light mixLight(Light a,Light b,float t){
 return {mix(a.incident,b.incident,t),mix(a.blocked,b.blocked,t),a.moment+(b.moment-a.moment)*t};
}
inline bool shadow(const Park& w,V from,V to){
 const V delta=to-from;
 const int steps=max(1,int(ceilf(delta.span())));
 for(int i=1;i<steps;i++){
   const V r=from+delta*(i/float(steps));
   const int c=cell(r.x,r.z);
   float top=w.height[c]*.01f;
   // Static terrain and packed building only. Small props/dynamic objects
   // use their separate draw/occlusion paths and are not baked into this field.
   if(w.solid[c]==1)top+=w.high[c];
   if(top>r.y+.05f)return true;
 }
 return false;
}

class StaticCache {
public:
 static constexpr int stride=2, meters=32, side=meters/stride+1;
 static constexpr int slots=5, maxProjections=128;
 static constexpr float nearRadius=48.f;
 Evidence stats;
 bool query(const Park& w,float x,float z,Light& out){
   if(x<0||x>MW-1||z<0||z>MH-1)return false;
   int tx=int(x)/meters, tz=int(z)/meters;
   if(!tiles)tiles.reset(new(std::nothrow) Bank);
   if(!tiles)return false;
   Tile& t=tiles->data[tz%slots][tx%slots];
   if(t.tx!=tx||t.tz!=tz||t.world!=&w)build(t,w,tx,tz);
   else stats.hits++;
   if(!t.valid)return false;
   const float sx=(x-tx*meters)/stride,sz=(z-tz*meters)/stride;
   const int a=min(int(sx),side-2),b=min(int(sz),side-2);
   const float dx=sx-a,dz=sz-b;
   const auto& v=t.light;
   out=mixLight(mixLight(v[b*side+a],v[b*side+a+1],dx),
                mixLight(v[(b+1)*side+a],v[(b+1)*side+a+1],dx),dz);
   return true;
 }
 void clear(){
   if(tiles)for(auto& row:tiles->data)for(auto& t:row)t.world=nullptr;
   stats={};
 }
 static float highlight(Light m,V eyeDirection,V surfaceNormal,float roughness) {
   if(m.moment.length()<1e-4f)return 0.f;
   const V half=(m.moment.normal()+eyeDirection).normal();
   const float front=clamp(half.dot(surfaceNormal));
   const float wide=sq(sq(front)), tight=sq(sq(wide));
   return m.direct()*mix(tight,wide,clamp(roughness));
 }
 static constexpr size_t maximumBytes(){return sizeof(StaticCache)+sizeof(Bank);}
private:
 struct Tile {
   const Park* world=nullptr;
   int tx=-1,tz=-1;
   bool valid=false;
   std::array<Light,side*side> light;
 };
 struct Bank{Tile data[slots][slots];};
 std::unique_ptr<Bank> tiles;
 void build(Tile& t,const Park& w,int tx,int tz){
   t.world=&w;t.tx=tx;t.tz=tz;t.valid=false;
   stats.tiles++;
   std::array<Projection,maxProjections> field;
   int count=0;
   const int x=tx*meters,z=tz*meters;
   for(int bz=max(0,(z-21)/32);bz<=min(MH/32-1,(z+meters+21)/32);bz++)
    for(int bx=max(0,(x-21)/32);bx<=min(MW/32-1,(x+meters+21)/32);bx++)
     for(int index:w.bins[bz*(MW/32)+bx]){
       const auto& prop=w.props[index];
       if(prop.k!=1)continue;
       auto lamp=Projection::parse(w,prop);
       const V d={lamp.source.x-clamp(lamp.source.x,x,x+meters),0,lamp.source.z-clamp(lamp.source.z,z,z+meters)};
       if(d.dot(d)>=lamp.radius*lamp.radius)continue;
       if(count>=maxProjections){stats.refused++;return;}
       field[count++]=lamp;
     }
   for(auto& a:t.light)a=Light{};
   stats.candidates+=count;
   for(int n=0;n<count;n++){
     const Projection& lamp=field[n];
     const int a=max(0,int(floorf((lamp.source.x-lamp.radius-x)/stride)));
     const int b=max(0,int(floorf((lamp.source.z-lamp.radius-z)/stride)));
     const int c=min(side-1,int(ceilf((lamp.source.x+lamp.radius-x)/stride)));
     const int d=min(side-1,int(ceilf((lamp.source.z+lamp.radius-z)/stride)));
     for(int j=b;j<=d;j++)for(int i=a;i<=c;i++){
        const int wx=x+i*stride,wz=z+j*stride;
        if(wx>=MW||wz>=MH)continue;
        const V p={float(wx),w.base(wx,wz)+.15f,float(wz)};
        const float influence=lamp.incident(p);
        if(influence<=0)continue;
        const bool blocked=shadow(w,p,lamp.source);
        stats.rays++;stats.blocked+=blocked;
        t.light[j*side+i].add(lamp,p,blocked,influence);
     }
   }
   t.valid=true;
 }
};
static_assert(StaticCache::maximumBytes()<192u*1024,"LUMINAR projection memory budget exceeded");
}

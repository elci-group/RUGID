#pragma once
#include "tissue-cooked.hpp"
#include <array>
#include <cstdint>
#include <optional>
#include <algorithm>
// Pure optical material role routing. No loads, health, injury, strength,
// attachment mechanics, contact solver, or physical/anatomical parameters.
namespace trauma_soft_visual {
enum class Role: uint8_t{Barrier=0x20,Dermis,Pad,Glide,Fascia,Muscle,Tendon,Ligament,Cartilage};
struct RGB{uint8_t r,g,b;};
using S=texmat::tissue::CookedSample;
struct Spec{Role id;uint8_t legacy;RGB tint;uint8_t rough,baseAO,seed;};
inline constexpr std::array<Spec,9> specs{{
 {Role::Barrier,0,{195,143,123},160,242,1},
 {Role::Dermis,0,{177,127,107},191,232,3},
 {Role::Pad,1,{215,184,107},204,235,5},
 {Role::Glide,1,{164,177,188},111,249,7},
 {Role::Fascia,2,{199,204,190},154,238,11},
 {Role::Muscle,2,{146,72,58},201,224,13},
 {Role::Tendon,2,{204,192,164},179,239,17},
 {Role::Ligament,2,{190,199,174},192,232,19},
 {Role::Cartilage,1,{129,179,180},118,246,23}
}};
inline constexpr unsigned count=9,mips=5,texels=341;
inline constexpr int absI(int a){return a<0?-a:a;}
inline constexpr uint8_t byte(int a){return uint8_t(a<0?0:a>255?255:a);}
inline constexpr unsigned off(unsigned mip){unsigned v=0;for(unsigned i=0;i<mip;i++)v+=(16>>i)*(16>>i);return v;}
inline constexpr int slot(Role r){int i=int(r)-0x20;return i>=0&&i<int(count)?i:-1;}
inline constexpr int height(unsigned j,int x,int y){
 x&=15;y&=15;auto s=specs[j];unsigned u=unsigned(x*131+y*197+s.seed*71);u^=u>>13;u*=0x85ebca6bu;int grain=(u>>27)&7;
 switch(j){
 case 0:return grain+absI((x&7)-4)+absI((y&7)-4);
 case 1:return absI(((x+y)&7)-4)*4+absI(((x-y)&7)-4)*3+grain;
 case 2:return absI((x&3)-2)*3+absI((y&3)-2)*3+grain;
 case 3:return grain/2+absI((x&7)-4);
 case 4:return absI(((x+y)&7)-4)*3+absI(((x-y)&7)-4)*2+grain;
 case 6:return absI((x&7)-4)*6+grain;
 case 7:return absI(((x+y/4)&7)-4)*5+absI((y&7)-4)+grain;
 case 8:return grain/2+absI((x&7)-4)+absI((y&7)-4);
 default:return grain;
 }
}
using Pages=std::array<S,count*texels>;
inline constexpr Pages cook(){
 Pages p{};
 for(unsigned k=0;k<count;k++){
  auto s=specs[k];auto base=k*texels;
  // The existing legacy Muscle page is intentionally exact at all mips.
  if(k==5){for(unsigned i=0;i<texels;i++)p[base+i]=texmat::tissue::CookedBank::data[2*texels+i];continue;}
  for(int y=0;y<16;y++)for(int x=0;x<16;x++){
   int dx=height(k,x+1,y)-height(k,x-1,y),dy=height(k,x,y+1)-height(k,x,y-1);
   p[base+16*y+x]={byte(128-2*dx),byte(128-2*dy),byte(s.rough+absI(dx)+absI(dy)/2-7),byte(s.baseAO-height(k,x,y)/3)};
  }
  for(unsigned l=1;l<mips;l++){
   unsigned n=16>>l,w=n*2,pre=off(l-1),now=off(l);
   for(unsigned y=0;y<n;y++)for(unsigned x=0;x<n;x++){
    auto i=base+pre+2*y*w+2*x;auto a=p[i],b=p[i+1],c=p[i+w],d=p[i+w+1];
    int nx=(a.nx+b.nx+c.nx+d.nx+2)/4,ny=(a.ny+b.ny+c.ny+d.ny+2)/4;
    int spread=(absI(a.nx-nx)+absI(b.nx-nx)+absI(c.nx-nx)+absI(d.nx-nx)+absI(a.ny-ny)+absI(b.ny-ny)+absI(c.ny-ny)+absI(d.ny-ny))/8;
    p[base+now+y*n+x]={byte(nx),byte(ny),byte((a.rough+b.rough+c.rough+d.rough+2)/4+spread),byte((a.ao+b.ao+c.ao+d.ao+2)/4)};
   }
  }
 }return p;
}
inline constexpr Pages pages=cook();
static_assert(sizeof(pages)==12276,"9 x 341 optical texels; no actor allocation");
struct Result{S channels;RGB tint;uint8_t legacyId;bool enhanced;};
inline std::optional<Result> sample(Role r,unsigned x,unsigned y,unsigned mip,bool enabled){
 int k=slot(r);if(k<0||mip>=mips)return std::nullopt;
 auto s=specs[k];unsigned n=16>>mip;
 if(!enabled){auto a=texmat::tissue::CookedBank::sample(s.legacy,x,y,mip);return Result{a,s.tint,s.legacy,false};}
 auto a=pages[k*texels+off(mip)+(y&(n-1))*n+(x&(n-1))];return Result{a,s.tint,s.legacy,true};
}
inline S legacyBone(unsigned x,unsigned y,unsigned mip){return texmat::tissue::CookedBank::sample(3,x,y,mip);}
}

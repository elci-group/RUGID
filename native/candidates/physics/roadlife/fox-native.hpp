#pragma once
#include "roadkill.hpp"
#include <openssl/evp.h>
#include <cstdio>
#include <string>
namespace teef_roadlife {
struct FoxVertex{float x,y,z,u,v,nx,ny,nz,r,g,b;};
struct FoxTriangle{uint32_t role;FoxVertex pts[3];};
static_assert(sizeof(FoxTriangle)==136);
constexpr const char* FoxSourceHash="d585fcf0f7dc0ea7f885fc5074456c1a9acf91411cb66b49352b742be81028a0";
constexpr unsigned FoxTriangles=118536;
inline Vec foxP(const FoxVertex&v){return {v.x,v.y,v.z};}
inline Vec foxN(const FoxVertex&v){return {v.nx,v.ny,v.nz};}
inline Vec cross(Vec a,Vec b){return{a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline double area(FoxTriangle a){return cross(foxP(a.pts[1])-foxP(a.pts[0]),foxP(a.pts[2])-foxP(a.pts[0])).length()*.5;}
class FoxBank{
 std::vector<FoxTriangle> tris_;
 public:
 bool load(const char*path,ModelBank& admission){tris_.clear();admission.foxSourcePinned=false;admission.foxFingerprint=0;
  if(!path)return false;FILE*f=fopen(path,"rb");if(!f)return false;
  unsigned char h[12]{};uint32_t n=0;bool ok=fread(h,1,12,f)==12&&!memcmp(h,"FXTRI02\0",8);if(ok)memcpy(&n,h+8,4);
  if(!ok||n!=FoxTriangles){fclose(f);return false;}
  std::vector<FoxTriangle> b(n);ok=fread(b.data(),sizeof(FoxTriangle),n,f)==n&&fgetc(f)==EOF&&!ferror(f);fclose(f);if(!ok)return false;
  EVP_MD_CTX* ctx=EVP_MD_CTX_new();unsigned char md[32];unsigned m=0;
  ok=ctx&&EVP_DigestInit_ex(ctx,EVP_sha256(),nullptr)==1&&EVP_DigestUpdate(ctx,h,12)==1&&EVP_DigestUpdate(ctx,b.data(),b.size()*sizeof(FoxTriangle))==1&&EVP_DigestFinal_ex(ctx,md,&m)==1&&m==32;
  if(ctx)EVP_MD_CTX_free(ctx);if(!ok)return false;char hex[65];for(unsigned i=0;i<32;i++)sprintf(hex+i*2,"%02x",md[i]);if(strcmp(hex,FoxSourceHash))return false;
  for(auto&t:b){if(t.role<77||t.role>83||area(t)<=1e-14)return false;for(auto&v:t.pts){if(!finite(foxP(v))||!finite(foxN(v))||fabs(foxN(v).length()-1)>.003||!std::isfinite(v.u)||!std::isfinite(v.v)||!std::isfinite(v.r)||!std::isfinite(v.g)||!std::isfinite(v.b))return false;}}
  tris_=std::move(b);admission.foxSourcePinned=true;memcpy(&admission.foxFingerprint,md,8);return true;
 }
 size_t size()const{return tris_.size();}
 size_t bytes()const{return tris_.size()*sizeof(FoxTriangle);}
 const std::vector<FoxTriangle>& triangles()const{return tris_;}
 static FoxVertex deform(const FoxVertex&v,Vec axis,double compression){
  axis=unit(axis);Vec centre{0,.23,.18},p=foxP(v),d=p-centre;double k=clamp(compression,0.,.07);double w=exp(-d.dot(d)/.12);
  if(k==0)return v;
  Vec pp=bodyDeform(p,axis,k,centre);Vec grad=(axis-d*(2*d.dot(axis)/.12))*w;
  double den=1.-k*grad.dot(axis);Vec nn=unit(foxN(v)+grad*(k*axis.dot(foxN(v))/den));
  FoxVertex out=v;out.x=pp.x;out.y=pp.y;out.z=pp.z;out.nx=nn.x;out.ny=nn.y;out.nz=nn.z;return out;
 }
 // Render-facing exact asset adapter: streamed native triangles, no arbitrary proxy body
 // substituted for pigeon or squirrel. Transform uses canonical roll/yaw, unchanged material/UV.
 
 template<class Emit> bool forEach(const Animal&a,const ModelBank&admission,Emit&&emit)const{
  if(a.kind!=Species::Fox||a.life==Life::Cleared||!admission.usable(a.kind)||tris_.size()!=FoxTriangles)return false;
  Vec ax=local(a.compressionAxis,a.yaw);double c=cos(-a.roll),s=sin(-a.roll);ax={ax.x*c-ax.y*s,ax.x*s+ax.y*c,ax.z};
  for(auto&t:tris_){FoxTriangle out=t;for(auto&v:out.pts){v=deform(v,ax,a.compression);auto transform=[&](Vec p){double c2=cos(a.roll),s2=sin(a.roll);return world({p.x*c2-p.y*s2,p.x*s2+p.y*c2,p.z},a.yaw);};
    Vec p=transform(foxP(v)-Vec{0,.23,.18})+a.p,n=unit(transform(foxN(v)));v.x=p.x;v.y=p.y;v.z=p.z;v.nx=n.x;v.ny=n.y;v.nz=n.z;
   }emit(out);}
  return true;
 }
};
}

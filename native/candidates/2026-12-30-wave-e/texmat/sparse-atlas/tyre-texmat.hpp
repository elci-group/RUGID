#pragma once
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <zlib.h>
namespace sptyre {
struct Atlas {
 std::vector<uint8_t> raw;
 static constexpr unsigned W=1024,H=1024,levels=11,tile=8,gridCount=21848,tileBytes=1124478,bytes=1211870,crc=2401995130u,mesh=2079786822u;
 static constexpr unsigned missing=0xffffffffu;
 static unsigned readU(const uint8_t*p){return unsigned(p[0])|unsigned(p[1])<<8|unsigned(p[2])<<16|unsigned(p[3])<<24;}
 bool valid()const{return raw.size()==bytes;}
 size_t residentBytes()const{return raw.capacity();}
 bool load(const char*path){
  raw.clear();if(!path)return false;FILE*f=fopen(path,"rb");if(!f)return false;
  uint8_t h[36]{};auto u=[&](int k){return readU(h+k);};
  bool ok=fread(h,1,36,f)==36&&!memcmp(h,"SPTYR2\0\0",8)&&u(8)==W&&u(12)==H&&u(16)==levels&&u(20)==gridCount&&u(24)==tileBytes&&u(28)==crc&&u(32)==mesh;
  if(ok){raw.resize(bytes);ok=fread(raw.data(),1,bytes,f)==bytes&&fgetc(f)==EOF&&crc32(0,raw.data(),bytes)==crc;}
  fclose(f);
  if(ok){
   unsigned idx=0,expected=0;
   for(unsigned w=W;w;w>>=1){unsigned k=std::min(w,tile),n=w/k,sz=k*k*6;
    for(unsigned j=0;j<n*n;j++){auto q=readU(raw.data()+4*idx++);if(q==missing)continue;if(q!=expected||q>tileBytes||sz>tileBytes-q){ok=false;break;}expected+=sz;}
    if(!ok)break;
   }
   ok=ok&&idx==gridCount&&expected==tileBytes;
  }
  if(!ok)std::vector<uint8_t>().swap(raw);
  return ok;
 }
 const uint8_t* texel(unsigned x,unsigned y,unsigned w,unsigned gridOff)const{
  unsigned k=std::min(w,tile),n=w/k,idx=gridOff+(y/k)*n+x/k;
  if(idx>=gridCount)return nullptr;unsigned off=readU(raw.data()+idx*4);if(off==missing)return nullptr;
  unsigned local=((y%k)*k+x%k)*6;
  return raw.data()+4*gridCount+off+local;
 }
 bool sample(float u,float v,float footprint,float out[6])const{
  if(!valid()||!std::isfinite(u)||!std::isfinite(v)||!std::isfinite(footprint))return false;
  float lod=std::clamp(log2f(std::max(1.f,footprint)),0.f,float(levels-1));unsigned m0=unsigned(lod),m1=std::min(m0+1,levels-1);
  float val[6]={};unsigned nx=W,ny=H,gridOff=0;
  for(unsigned m=0;m<=m1;m++){
   if(m==m0||m==m1){float fx=(u-floorf(u))*nx-.5f,fy=(v-floorf(v))*ny-.5f,tx=fx-floorf(fx),ty=fy-floorf(fy);
    int ix=int(floorf(fx)),iy=int(floorf(fy));auto wrap=[](int x,unsigned n){return unsigned((x%int(n)+int(n))%int(n));};
    unsigned x0=wrap(ix,nx),x1=wrap(ix+1,nx),y0=wrap(iy,ny),y1=wrap(iy+1,ny);
    const uint8_t*tap[]={texel(x0,y0,nx,gridOff),texel(x1,y0,nx,gridOff),texel(x0,y1,nx,gridOff),texel(x1,y1,nx,gridOff)};
    float lw=m0==m1?1.f:m==m0?1.f-(lod-m0):lod-m0,ws[]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};
    for(unsigned k=0;k<4;k++){if(!tap[k])return false;for(unsigned c=0;c<6;c++)val[c]+=lw*ws[k]*tap[k][c];}
   }
   unsigned k=std::min(nx,tile);gridOff+=(nx/k)*(ny/k);nx=std::max(1u,nx/2);ny=std::max(1u,ny/2);
  }
  float x=val[0]*(2.f/255.f)-1.f,y=1.f-val[1]*(2.f/255.f),z=val[2]*(2.f/255.f)-1.f;
  float l=sqrtf(x*x+y*y+z*z);if(!(l>1e-6f)){out[0]=out[1]=0;out[2]=1;}else{out[0]=x/l;out[1]=y/l;out[2]=z/l;}
  for(unsigned c=3;c<6;c++)out[c]=std::clamp(val[c]/255.f,0.f,1.f);return true;
 }
};
}

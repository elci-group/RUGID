#pragma once
#include <vector>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <cmath>
#include <algorithm>
#include <zlib.h>
namespace sptyre_dense {
struct Atlas{
 std::vector<uint8_t> raw;
 static constexpr unsigned W=1024,H=1024,levels=11,bytes=8388606,crc=317976174u,mesh=2079786822u;
 bool valid()const{return raw.size()==bytes;}
 bool load(const char*path){
   raw.clear();if(!path)return false;FILE*f=fopen(path,"rb");if(!f)return false;
   unsigned char h[32]{};auto u=[&](int k){return unsigned(h[k])|unsigned(h[k+1])<<8|unsigned(h[k+2])<<16|unsigned(h[k+3])<<24;};
   bool ok=fread(h,1,32,f)==32&&!memcmp(h,"SPTYR1\0\0",8)&&u(8)==W&&u(12)==H&&u(16)==levels&&u(20)==bytes&&u(24)==crc&&u(28)==mesh;
   if(ok){raw.resize(bytes);ok=fread(raw.data(),1,bytes,f)==bytes&&fgetc(f)==EOF&&crc32(0,raw.data(),bytes)==crc;}
   fclose(f);if(!ok)raw.clear();return ok;
 }
 void sample(float u,float v,float footprint,float out[6])const{
   float lod=std::clamp(log2f(std::max(1.f,footprint)),0.f,float(levels-1));unsigned m0=unsigned(lod),m1=std::min(m0+1,levels-1);
   float val[6]={};unsigned nx=W,ny=H,off=0;
   for(unsigned m=0;m<=m1;m++){
     if(m==m0||m==m1){float fx=(u-floorf(u))*nx-.5f,fy=(v-floorf(v))*ny-.5f,tx=fx-floorf(fx),ty=fy-floorf(fy);
       int ix=int(floorf(fx)),iy=int(floorf(fy));auto wrap=[](int x,unsigned n){return unsigned((x%int(n)+int(n))%int(n));};
       unsigned x0=wrap(ix,nx),x1=wrap(ix+1,nx),y0=wrap(iy,ny),y1=wrap(iy+1,ny),tap[]={y0*nx+x0,y0*nx+x1,y1*nx+x0,y1*nx+x1};
       float lw=m0==m1?1.f:m==m0?1.f-(lod-m0):lod-m0,ws[]={(1-tx)*(1-ty),tx*(1-ty),(1-tx)*ty,tx*ty};
       for(unsigned k=0;k<4;k++)for(unsigned c=0;c<6;c++)val[c]+=lw*ws[k]*raw[off+tap[k]*6+c];
     }
     off+=nx*ny*6;nx=std::max(1u,nx/2);ny=std::max(1u,ny/2);
   }
   // native V=1-source V; the derivative bitangent flips with it. Decode source glTF linear normals.
   float x=val[0]*(2.f/255.f)-1.f,y=1.f-val[1]*(2.f/255.f),z=val[2]*(2.f/255.f)-1.f;
   float l=sqrtf(x*x+y*y+z*z);if(!(l>1e-6f)){out[0]=out[1]=0;out[2]=1;}else{out[0]=x/l;out[1]=y/l;out[2]=z/l;}for(unsigned c=3;c<6;c++)out[c]=std::clamp(val[c]/255.f,0.f,1.f);
 }
};
}

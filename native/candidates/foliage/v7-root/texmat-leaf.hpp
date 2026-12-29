#pragma once
#include "platform_map_io.hpp"
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cmath>
#include <vector>
namespace texmat {
class Bank {
   static constexpr unsigned Size=64, Count=121, Bytes=Size*Size*4, Last=6;
   std::vector<uint8_t> levels[Last+1];
   uint64_t low=0,high=0;
   bool live=false;
   unsigned activeCount=0;
   static uint64_t readLE(const uint8_t* p,unsigned n){
     uint64_t r=0;for(unsigned k=0;k<n;k++)r|=uint64_t(p[k])<<(8*k);return r;
   }
   static uint32_t checksum(const uint8_t* p,size_t n){
#ifdef TEEF_MAP_IO
     return uint32_t(crc32(0,p,static_cast<uInt>(n)));
#else
     uint32_t result=0xffffffffu;
     for(size_t i=0;i<n;i++){result^=p[i];for(int b=0;b<8;b++)result=(result>>1)^(0xedb88320u&(0u-(result&1u)));}
     return ~result;
#endif
   }
   bool present(unsigned i) const {return i<activeCount&&(((i<64?low:high)>>(i%64))&1);}
public:
   static constexpr unsigned baseSize=Size,maxId=Count-1;
   Bank(){
     const char* flag=std::getenv("TEEF_TEXMAT");
     if(flag&&std::strcmp(flag,"1")==0) {
       const char* name=TEEF_MAP_FILE("texmat.bin");
#ifndef POLLO_PS4
       if(const char* overrideForTests=std::getenv("TEEF_TEXMAT_BANK"))name=overrideForTests;
#endif
       live=load(name);
       std::printf("TEEF TexMat v1: %s (%u cooked pages, %zu bytes resident)\n",
          live?"on":"INVALID; original surfaces",live?activeCount-3u:0u,byteSize());
     }
   }
   bool enabled()const{return live;}
   size_t byteSize()const{size_t n=0;for(const auto& a:levels)n+=a.size();return n;}
   bool load(const char* path){
     FILE* file=std::fopen(path,"rb");if(!file)return false;
     uint8_t head[40]{};
     bool ok=std::fread(head,1,sizeof(head),file)==sizeof(head)&&!std::memcmp(head,"TXMAT1\0\0",8)
         &&readLE(head+8,4)==Size;
     const auto count=readLE(head+12,4);
     ok=ok&&(count==66||count==78||count==102||count==120||count==Count)&&readLE(head+20,4)==count*Bytes
         &&readLE(head+24,8)==0xffffffffffff8fffull&&readLE(head+32,8)==((1ull<<(count-64))-1);
     std::vector<uint8_t> bytes;
     if(ok){
       bytes.resize(count*Bytes);
       ok=std::fread(bytes.data(),1,bytes.size(),file)==bytes.size()&&std::fgetc(file)==EOF
         &&!std::ferror(file)&&readLE(head+16,4)==checksum(bytes.data(),bytes.size());
     }
     std::fclose(file);
     if(!ok)return false;
     activeCount=static_cast<unsigned>(count);levels[0].swap(bytes);low=readLE(head+24,8);high=readLE(head+32,8);
     for(unsigned mip=1;mip<=Last;mip++){
       unsigned m=Size>>mip,n=m*2;
       const auto& src=levels[mip-1];
       auto& dst=levels[mip];dst.resize(activeCount*m*m*4);
       for(unsigned id=0;id<activeCount;id++)for(unsigned y=0;y<m;y++)for(unsigned x=0;x<m;x++){
         unsigned a=(id*n*n+(2*y)*n+2*x)*4,c=(id*m*m+y*m+x)*4;
         const unsigned at[]={a,a+4,a+4*n,a+4*n+4};
         for(unsigned i=0;i<4;i++){
           if(i==2){
             float ss=0,rr=0,xx=0,yy=0;
             for(unsigned j:at){const float u=(float(src[j])-128)/127,v=(float(src[j+1])-128)/127;
               xx+=u;yy+=v;ss+=u*u+v*v; rr+=float(src[j+2])*src[j+2];}
             float spread=ss*.25f-(xx*xx+yy*yy)*.0625f;
             float out=std::sqrt(rr*.25f+.49f*255.f*255.f*(spread>0?spread:0));
             dst[c+i]=uint8_t(out>254.5f?255:out+.5f);
           }else dst[c+i]=uint8_t((unsigned(src[at[0]+i])+src[at[1]+i]+src[at[2]+i]+src[at[3]+i]+2)>>2);
         }
       }
     }
     live=true;return true;
   }
   const uint8_t* tile(unsigned i,unsigned mip=0)const{
     if(!live||!present(i)||mip>Last)return nullptr;
     const unsigned n=Size>>mip;return levels[mip].data()+i*n*n*4;
   }
   const uint8_t* sample(unsigned i,float u,float v,unsigned mip)const{
     if(!live||!present(i))return nullptr;
     mip=mip>Last?Last:mip;const unsigned n=Size>>mip;
     const unsigned x=unsigned(int(std::floor(u*n)))&(n-1),y=unsigned(int(std::floor(v*n)))&(n-1);
     return &levels[mip][(i*n*n+y*n+x)*4];
   }
   static const Bank& shared(){static const Bank one;return one;}
};
}

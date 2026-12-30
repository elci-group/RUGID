#pragma once
#include <array>
#include <vector>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <cstring>
#include <algorithm>
#include <zlib.h>
namespace clubrush {
constexpr uint32_t Faces=39952, VertexBytes=16, RecordBytes=28;
constexpr uint32_t RawCRC=1636439124u, RoleCRC=1432993454u;
constexpr uint64_t RawFNV=3371204462264368084ull, RoleFNV=9468953719790135670ull;
inline uint32_t crc(const std::vector<uint8_t>& v){return uint32_t(crc32(0,v.data(),v.size()));}
inline uint32_t crc(const uint8_t*p,size_t n){return uint32_t(crc32(0,p,n));}
inline uint64_t fnv(const uint8_t*p,size_t n){uint64_t h=14695981039346656037ull;for(size_t i=0;i<n;i++)h=(h^p[i])*1099511628211ull;return h;}
inline uint64_t rd(const uint8_t*p,unsigned n){uint64_t a=0;for(unsigned i=0;i<n;i++)a|=uint64_t(p[i])<<(i*8);return a;}
inline float rf(const uint8_t*p){uint32_t i=uint32_t(rd(p,4));float a;memcpy(&a,&i,4);return a;}
inline bool exact(const char*path,uint8_t*head,size_t hn,std::vector<uint8_t>&out,size_t n){
 FILE*f=fopen(path,"rb");if(!f)return false;
 out.resize(n);
 const bool ok=fread(head,1,hn,f)==hn&&fread(out.data(),1,n,f)==n&&fgetc(f)==EOF&&!ferror(f);fclose(f);
 return ok;
}
struct Role{uint32_t role=0;float uv[3][2]{};};
struct Binding{
 std::vector<Role> records;
 bool load(const char*path,const std::vector<uint8_t>& raw){
  records.clear();if(raw.size()!=size_t(Faces)*3*VertexBytes||crc(raw)!=RawCRC||fnv(raw.data(),raw.size())!=RawFNV)return false;
  uint8_t head[40]{};std::vector<uint8_t> b;
  if(!exact(path,head,sizeof head,b,size_t(Faces)*RecordBytes)||memcmp(head,"CRUV001\0",8)||rd(head+8,4)!=Faces||rd(head+12,4)!=RecordBytes||
    rd(head+16,8)!=RawFNV||rd(head+24,4)!=RawCRC||rd(head+28,4)!=RoleCRC||rd(head+32,8)!=RoleFNV||crc(b)!=RoleCRC||fnv(b.data(),b.size())!=RoleFNV)return false;
  std::vector<Role> verified(Faces);
  for(size_t i=0;i<verified.size();i++){
   const uint8_t*p=b.data()+i*RecordBytes;Role&r=verified[i];r.role=rd(p,4);
   if(r.role!=0&&(r.role<71||r.role>77))return false;
   for(unsigned j=0;j<3;j++)for(unsigned k=0;k<2;k++){r.uv[j][k]=rf(p+4+(j*2+k)*4);if(!std::isfinite(r.uv[j][k])||fabsf(r.uv[j][k])>1e4f)return false;}
   float d=(r.uv[1][0]-r.uv[0][0])*(r.uv[2][1]-r.uv[0][1])-(r.uv[1][1]-r.uv[0][1])*(r.uv[2][0]-r.uv[0][0]);
   if(r.role&&fabsf(d)<1e-6f)return false;
  }
  records.swap(verified);return true;
 }
 const Role* get(size_t i)const{return i<records.size()?&records[i]:nullptr;}
};
struct Bank{
 std::array<std::vector<uint8_t>,7> mips;bool ready=false;
 bool load(const char*path){
  ready=false;for(auto&v:mips)v.clear();
  uint8_t head[32]{};std::vector<uint8_t>b;constexpr size_t Bytes=7*64*64*4;
  constexpr uint32_t CRC=3151950734u;constexpr uint64_t FNV=12185247777811670960ull;
  if(!exact(path,head,sizeof head,b,Bytes)||memcmp(head,"CRTX001\0",8)||rd(head+8,4)!=64||rd(head+12,4)!=7||rd(head+16,8)!=FNV||rd(head+24,4)!=CRC||rd(head+28,4)!=Bytes||crc(b)!=CRC||fnv(b.data(),b.size())!=FNV)return false;
  mips[0].swap(b);
  for(unsigned m=1;m<7;m++){
   unsigned n=64u>>(m-1),nn=n/2;const auto&src=mips[m-1];auto&dst=mips[m];dst.resize(7u*nn*nn*4);
   for(unsigned role=0;role<7;role++)for(unsigned y=0;y<nn;y++)for(unsigned x=0;x<nn;x++){
    unsigned a=(role*n*n+2*y*n+2*x)*4,c=(role*nn*nn+y*nn+x)*4;
    unsigned at[]={a,a+4,a+4*n,a+4*n+4};
    for(unsigned k=0;k<4;k++)if(k==2){
     float ss=0,rr=0,xx=0,yy=0;for(unsigned j:at){float u=(float(src[j])-128)/127,v=(float(src[j+1])-128)/127;xx+=u;yy+=v;ss+=u*u+v*v;rr+=float(src[j+2])*src[j+2];}
     float spread=ss*.25f-(xx*xx+yy*yy)*.0625f;float out=std::sqrt(rr*.25f+.49f*255.f*255.f*(spread>0?spread:0));dst[c+k]=uint8_t(out>254.5f?255:out+.5f);
    }else dst[c+k]=uint8_t((unsigned(src[at[0]+k])+src[at[1]+k]+src[at[2]+k]+src[at[3]+k]+2)>>2);
   }
  }
  ready=true;return true;
 }
 const uint8_t* tile(unsigned role,unsigned mip)const{
  if(!ready||role<71||role>77||mip>6)return nullptr;unsigned n=64u>>mip;return mips[mip].data()+(role-71)*n*n*4;
 }
 size_t resident()const{size_t bytes=0;for(const auto&m:mips)bytes+=m.size();return bytes;}
};
}

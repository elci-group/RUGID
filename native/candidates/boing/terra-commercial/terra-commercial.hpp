#pragma once
#include <cstdint>
#include <cstring>
#include <zlib.h>
namespace terra_commercial {
struct Range{uint32_t start,count;uint8_t tag,lamp;};
struct P{float x,y,z,r;int n;};
struct Patch{const char*name;uint32_t count,oldcrc,newcrc;const Range*r;size_t nr;P p[6];bool turn;};
constexpr Range R_Truck[]={{0,5604,0,0},{5604,3612,1,0},{9216,3612,2,0},{12828,4572,3,0},{17400,4572,4,0},{21972,3612,5,0},{25584,3612,6,0},{29196,28048,0,0},{57244,152,0,3},{57396,76,0,7},{57472,156,0,0},{57628,152,0,2},{57780,76,0,6},{57856,20598,0,0},{78454,376,0,5},{78830,188,0,7},{79018,782,0,0},{79800,376,0,4},{80176,188,0,6},{80364,10008,0,0},{90372,188,0,7},{90560,188,0,0},{90748,188,0,5},{90936,188,0,0},{91124,188,0,9},{91312,4000,0,0},{95312,188,0,6},{95500,188,0,0},{95688,188,0,4},{95876,188,0,0},{96064,188,0,8},{96252,4180,0,0}};
constexpr Patch P_Truck={"Truck",100432,3237535414u,1124152152u,R_Truck,sizeof(R_Truck)/sizeof(Range),{{2.7057499886f,0.5109568238f,-0.9649999738f,0.5110001419f,3612},{2.7057499886f,0.5109568238f,0.9649999738f,0.5110001419f,3612},{-1.5542500019f,0.5109568238f,-0.9649999738f,0.5110001369f,4572},{-1.5542500019f,0.5109568238f,0.9649999738f,0.5110001369f,4572},{-2.8442499638f,0.5109568238f,-0.9649999738f,0.5110001120f,3612},{-2.8442499638f,0.5109568238f,0.9649999738f,0.5110001120f,3612}},true};
constexpr Range R_Van[]={{0,4664,0,255},{4664,4608,1,255},{9272,268,0,255},{9540,4608,2,255},{14148,268,0,255},{14416,4608,3,255},{19024,396,0,255},{19420,4608,4,255},{24028,396,0,255}};
constexpr Patch P_Van={"Van",24424,3398952591u,1490571356u,R_Van,sizeof(R_Van)/sizeof(Range),{{-1.5349999666f,0.3427950001f,0.8446000218f,0.3429132134f,4608},{-1.5349999666f,0.3427950001f,-0.8446000218f,0.3429132134f,4608},{1.5349999666f,0.3427950001f,0.8446000218f,0.3429132134f,4608},{1.5349999666f,0.3427950001f,-0.8446000218f,0.3429132134f,4608},{0.0000000000f,0.0000000000f,0.0000000000f,0.0000000000f,0},{0.0000000000f,0.0000000000f,0.0000000000f,0.0000000000f,0}},false};
inline const Patch* find(const char*n){if(!std::strcmp(n,"Truck"))return &P_Truck;if(!std::strcmp(n,"Van"))return &P_Van;return nullptr;}
inline void transform(unsigned char*rec,uint8_t tag,uint8_t lamp,bool turn){rec[4]=tag;if(lamp!=255)rec[5]=lamp;if(turn)for(int k=0;k<3;k++){rec[8+k*20+3]^=128;rec[8+k*20+11]^=128;}}
template<typename Fleet> bool apply(Fleet& f){
 const auto*p=find(f.name.c_str());if(!p||f.two||f.faces.size()!=p->count)return false;
 using Tri=typename Fleet::Tri;static_assert(sizeof(Tri)==68);static_assert(sizeof(f.wh)/sizeof(f.wh[0])==6);
 auto*raw=reinterpret_cast<unsigned char*>(f.faces.data());const size_t sz=f.faces.size()*68;if(crc32(0,raw,sz)!=p->oldcrc)return false;
 uint32_t cursor=0;for(size_t k=0;k<p->nr;k++){auto&r=p->r[k];if(r.start!=cursor||r.tag>6||r.count>p->count-cursor||(r.lamp!=255&&r.lamp>9))return false;cursor+=r.count;}if(cursor!=p->count)return false;
 uint32_t crc=0;unsigned char rec[68];for(size_t k=0;k<p->nr;k++){auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++){memcpy(rec,raw+68*i,68);transform(rec,r.tag,r.lamp,p->turn);crc=crc32(crc,rec,68);}}if(crc!=p->newcrc)return false;
 for(size_t k=0;k<p->nr;k++){auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++)transform(raw+68*i,r.tag,r.lamp,p->turn);}
 for(int i=0;i<6;i++){auto&q=p->p[i];f.wh[i].c={q.x,q.y,q.z};f.wh[i].rad=q.r;f.wh[i].count=q.n;}
 if(p->turn){f.head[0]={};f.head[1]={};f.headCount[0]=f.headCount[1]=0;for(auto&t:f.faces)if(t.lamp==2||t.lamp==3){int k=t.lamp-2;for(auto&v:t.p)f.head[k]=f.head[k]+V{v[0],v[1],v[2]};f.headCount[k]+=3;}for(int k=0;k<2;k++)if(f.headCount[k])f.head[k]=f.head[k]/f.headCount[k];}
 return true;
}
}

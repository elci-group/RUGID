#pragma once
#include <cstdint>
#include <cstring>
#include <zlib.h>
namespace terra_axle {
struct Range{uint32_t start,count;uint8_t tag;};
struct P{float x,y,z,r;int n;};
struct Patch{const char*name;uint32_t count,oldcrc,newcrc;const Range*r;size_t nr;P p[2];};
constexpr Range R_Lime20[]={{0,6420,2},{6420,372,0},{6792,6420,1},{13212,16448,0}};
constexpr Patch P_Lime20={"Lime20",29660,1680947223u,3667375457u,R_Lime20,sizeof(R_Lime20)/sizeof(Range),{{0.5232426524f,0.2547999485f,-0.0000000000f,0.2548000948f,6420},{-0.4997573495f,0.2548000081f,-0.0000000000f,0.2548000352f,6420}}};
constexpr Range R_LimeGen4[]={{0,6420,2},{6420,372,0},{6792,6420,1},{13212,16853,0}};
constexpr Patch P_LimeGen4={"LimeGen4",30065,3069587979u,3549201963u,R_LimeGen4,sizeof(R_LimeGen4)/sizeof(Range),{{0.5678686500f,0.3267999454f,-0.0000000000f,0.3268001208f,6420},{-0.5521312952f,0.3268000050f,-0.0000000000f,0.3268000382f,6420}}};
constexpr Range R_LimeScooter[]={{0,4688,2},{4688,372,0},{5060,4688,1},{9748,11648,0}};
constexpr Patch P_LimeScooter={"LimeScooter",21396,108156298u,2920323902u,R_LimeScooter,sizeof(R_LimeScooter)/sizeof(Range),{{0.5161499977f,0.1531221347f,-0.0000000000f,0.1532000303f,4688},{-0.5268499851f,0.1277221518f,-0.0000000000f,0.1278000370f,4688}}};
inline const Patch* find(const char*n){if(!std::strcmp(n,"Lime20"))return &P_Lime20;if(!std::strcmp(n,"LimeGen4"))return &P_LimeGen4;if(!std::strcmp(n,"LimeScooter"))return &P_LimeScooter;return nullptr;}
// Apply after FleetMesh::load; no mutation on unknown name, size or CRC mismatch.
template<typename Fleet> bool apply(Fleet& f){
 const auto*p=find(f.name.c_str()); if(!p||!f.two||f.faces.size()!=p->count)return false;
 using Tri=typename Fleet::Tri;static_assert(sizeof(Tri)==68);
 auto*raw=reinterpret_cast<unsigned char*>(f.faces.data()); const size_t size=f.faces.size()*68;
 if(crc32(0,raw,size)!=p->oldcrc)return false;
 // Validate range table before mutating.
 uint32_t cursor=0;for(size_t k=0;k<p->nr;k++){const auto&r=p->r[k];if(r.start!=cursor||r.tag>2||r.count>p->count-cursor)return false;cursor+=r.count;}if(cursor!=p->count)return false;
 // Verify prospective result without allocating a duplicate of the mesh.
 uint32_t crc=0; unsigned char rec[68];for(size_t k=0;k<p->nr;k++){const auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++){std::memcpy(rec,raw+68*i,68);rec[4]=r.tag;crc=crc32(crc,rec,68);}}
 if(crc!=p->newcrc)return false;
 for(size_t k=0;k<p->nr;k++){const auto&r=p->r[k];for(uint32_t i=r.start;i<r.start+r.count;i++)f.faces[i].wheel=r.tag;}
 for(int i=0;i<2;i++){const auto&q=p->p[i];f.wh[i].c={q.x,q.y,q.z};f.wh[i].rad=q.r;f.wh[i].count=q.n;}
 for(int i=2;i<4;i++){f.wh[i].rad=0;f.wh[i].count=0;}
 return true;
}
}

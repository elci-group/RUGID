#pragma once
#include "mesh-scope.hpp"
#include <fstream>
#include <cstring>
#include <zlib.h>
namespace meshscope {
struct Vertex {float x,y,z,u,v;};struct Record{unsigned char role,r,g,b;Vertex p[3];};static_assert(sizeof(Record)==64);
inline std::vector<Record> readScene(const char* path){
 std::ifstream in(path,std::ios::binary);char magic[8];uint32_t n=0;in.read(magic,8);in.read((char*)&n,4);
 if(!in||memcmp(magic,"WLTRI01",7)||n!=90520)throw std::runtime_error("scene source mismatch");
 std::vector<Record> r(n);in.read((char*)r.data(),n*sizeof(Record));if(!in||in.peek()!=EOF)throw std::runtime_error("scene length mismatch");return r;
}
inline std::vector<Tri> convert(const std::vector<Record>&r){std::vector<Tri> t;t.reserve(r.size());for(size_t i=0;i<r.size();i++){auto&p=r[i];auto P=[](Vertex v){return V{v.x,v.y,v.z};};t.push_back({P(p.p[0]),P(p.p[1]),P(p.p[2]),i+1,p.role,p.r,p.g,p.b});}return t;}
inline Box domain(){return {{-60,-2,-57},{60,30,57}};}
inline std::vector<Tri> readMini(const char* path,V offset,uint64_t start){
 std::ifstream f(path,std::ios::binary|std::ios::ate);auto n=f.tellg();if(n<20||n>(8<<20))throw std::runtime_error("mini input size");std::vector<unsigned char> b(size_t(n),0);f.seekg(0);f.read((char*)b.data(),n);
 auto u=[](const unsigned char*p){uint32_t q;memcpy(&q,p,4);return q;};auto fl=[](const unsigned char*p){float v;memcpy(&v,p,4);return v;};
 if(!f||memcmp(b.data(),"HATCHZ2",8)||u(b.data()+8)!=26804||u(b.data()+12)!=26804*92)throw std::runtime_error("mini format");
 std::vector<unsigned char> raw(u(b.data()+12));uLongf out=raw.size();uLong in=b.size()-20;
 if(uncompress2(raw.data(),&out,b.data()+20,&in)!=Z_OK||out!=raw.size()||in!=b.size()-20||crc32(0,raw.data(),out)!=u(b.data()+16))throw std::runtime_error("mini CRC");
 std::vector<Tri> t;
 for(size_t i=0;i<26804;i++){auto p=raw.data()+i*92;if((p[5]&3)==1)continue;V q[3];for(int j=0;j<3;j++){auto v=p+8+j*28;q[j]=V{fl(v),fl(v+4),fl(v+8)}+offset;}
 t.push_back({q[0],q[1],q[2],start+i,p[0],p[1],p[2],p[3]});}return t;
}
}

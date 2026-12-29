#pragma once
#include "scene.hpp"
namespace meshscope {
// File-backed, bounded materialization. The source index is immutable and includes
// record CRCs. Every load verifies all source bytes sequentially, but retains only
// selected chunk records. This is residency control, not an I/O bandwidth claim.
class StreamDirectory {
 struct Entry{uint32_t chunk,crc;};struct Desc{Box bounds;uint32_t records=0;};
 std::vector<Entry> entries;std::vector<Desc> descriptors;Box known;
 static uint32_t header(std::istream&in){char h[8];uint32_t n=0;in.read(h,8);in.read((char*)&n,4);if(!in||memcmp(h,"WLTRI01",7)||n!=90520)throw std::runtime_error("source header mismatch");return n;}
 static Record next(std::istream&in){Record r;in.read((char*)&r,sizeof(r));if(!in)throw std::runtime_error("short source record");return r;}
 static Tri toTri(Record r,uint32_t i){auto p=[](Vertex v){return V{v.x,v.y,v.z};};return {p(r.p[0]),p(r.p[1]),p(r.p[2]),uint64_t(i)+1,r.role,r.r,r.g,r.b};}
 static uint32_t crc(const Record&r){return static_cast<uint32_t>(crc32(0,reinterpret_cast<const unsigned char*>(&r),sizeof(r)));}
public:
 StreamDirectory(std::istream&in,Box coverage):known(coverage){
  if(!known.valid())throw std::invalid_argument("invalid known domain");auto n=header(in);entries.reserve(n);std::map<std::pair<int,int>,uint32_t> ids;
  for(uint32_t i=0;i<n;i++){auto r=next(in);auto t=toTri(r,i);if(!known.has(t.a)||!known.has(t.b)||!known.has(t.c)||!finite(t.a)||!finite(t.b)||!finite(t.c))throw std::runtime_error("invalid source position");V c=t.centre();auto key=std::make_pair(int(std::floor(c.x/12)),int(std::floor(c.z/12)));
   auto [it,add]=ids.emplace(key,uint32_t(descriptors.size()));if(add)descriptors.emplace_back();auto&d=descriptors[it->second];d.bounds.add(t.bounds());++d.records;entries.push_back({it->second,crc(r)});
  }if(in.peek()!=EOF)throw std::runtime_error("source trailing bytes");
 }
 size_t indexBytes()const{return entries.capacity()*sizeof(Entry)+descriptors.capacity()*sizeof(Desc);}
 size_t chunks()const{return descriptors.size();}
 Scope load(std::istream&in,Box b,uint64_t generation,size_t maxChunks,size_t maxTriangles)const{
  if(!b.valid()||!known.has(b.a)||!known.has(b.b)||!generation)throw std::invalid_argument("uncovered stream envelope");
  std::vector<uint8_t> keep(descriptors.size());size_t count=0,faces=0;for(size_t i=0;i<descriptors.size();i++){if(descriptors[i].bounds.overlaps(b)){keep[i]=1;++count;faces+=descriptors[i].records;}}
  if(count>maxChunks||faces>maxTriangles)throw std::length_error("stream budget exceeded before source materialization");
  if(!faces)throw std::invalid_argument("empty optical scope unsupported");
  auto n=header(in);if(n!=entries.size())throw std::runtime_error("source count changed");std::vector<Tri> active;active.reserve(faces);
  for(uint32_t i=0;i<n;i++){auto r=next(in);auto e=entries[i];if(crc(r)!=e.crc)throw std::runtime_error("stale source record");if(keep[e.chunk])active.push_back(toTri(r,i));}
  if(in.peek()!=EOF||active.size()!=faces)throw std::runtime_error("source extent changed");
  auto m=std::make_shared<Mesh>(std::move(active),known,generation);return Scope::make(m,b,maxChunks,maxTriangles);
 }
};
}

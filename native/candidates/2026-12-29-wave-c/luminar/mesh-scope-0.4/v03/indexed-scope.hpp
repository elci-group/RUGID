#pragma once
#include "scene.hpp"
#include <openssl/sha.h>
#include <sys/stat.h>
#include <unistd.h>
#include <cerrno>
#include <array>
#include <cstring>
namespace meshscope {
using Digest=std::array<unsigned char,32>;
inline Digest sha(const void*p,size_t n){Digest d{};SHA256(static_cast<const unsigned char*>(p),n,d.data());return d;}
struct Packed{uint32_t sourceIndex;Record raw;};static_assert(sizeof(Packed)==68);
inline Tri packTri(const Packed&r){auto P=[](Vertex v){return V{v.x,v.y,v.z};};return {P(r.raw.p[0]),P(r.raw.p[1]),P(r.raw.p[2]),uint64_t(r.sourceIndex)+1,r.raw.role,r.raw.r,r.raw.g,r.raw.b};}
inline void exactWrite(int fd,const void*p,size_t n,uint64_t off){
 auto* b=static_cast<const unsigned char*>(p);
 while(n){ssize_t r=pwrite(fd,b,n,off);if(r<0&&errno==EINTR)continue;if(r<=0)throw std::runtime_error("packed write failed");n-=size_t(r);b+=r;off+=uint64_t(r);}
}
inline void exactRead(int fd,void*p,size_t n,uint64_t off){
 auto*b=static_cast<unsigned char*>(p);
 while(n){ssize_t r=pread(fd,b,n,off);if(r<0&&errno==EINTR)continue;if(r<=0)throw std::runtime_error("packed chunk short read");n-=size_t(r);b+=r;off+=uint64_t(r);}
}
struct ChunkEntry{Box bounds;uint64_t offset=0;uint32_t count=0;Digest digest{};};
struct ActiveIndexed{Scope scope;std::vector<Packed> records;uint64_t payloadRead=0;size_t chunksRead=0;};
// Trust anchor: descriptor digest is computed during a trusted source cook.
// Store the expected root separately from an untrusted payload. A selected
// chunk must verify SHA256 before materialization. Unselected payload corruption
// is deliberately detected at next admission, not by each local read.
class IndexedDirectory {
 Box known_;std::vector<ChunkEntry> entries_;uint64_t extent_=0;
 Digest root_{};
 static void put(std::vector<unsigned char>&b,uint64_t x,unsigned n){for(unsigned i=0;i<n;i++)b.push_back((x>>(8*i))&255);}
 static void putD(std::vector<unsigned char>&b,double x){uint64_t q;memcpy(&q,&x,8);put(b,q,8);}
 std::vector<unsigned char> serialize()const{
  std::vector<unsigned char>b;const char magic[]="LMSC03";b.insert(b.end(),magic,magic+6);
  for(auto v:{known_.a,known_.b})for(int i=0;i<3;i++)putD(b,v[i]);
  put(b,extent_,8);put(b,entries_.size(),4);
  for(const auto&e:entries_){for(auto v:{e.bounds.a,e.bounds.b})for(int i=0;i<3;i++)putD(b,v[i]);put(b,e.offset,8);put(b,e.count,4);b.insert(b.end(),e.digest.begin(),e.digest.end());}
  return b;
 }
 Digest digestRoot()const{auto b=serialize();return sha(b.data(),b.size());}
 IndexedDirectory()=default;
public:
 static IndexedDirectory cook(int fd,const std::vector<Record>&source,Box coverage){
  if(source.size()!=90520||!coverage.valid())throw std::invalid_argument("unexpected source");
  IndexedDirectory d;d.known_=coverage;std::map<std::pair<int,int>,std::vector<Packed>> grouped;
  for(size_t i=0;i<source.size();i++){Packed r{uint32_t(i),source[i]};auto t=packTri(r);if(!finite(t.a)||!finite(t.b)||!finite(t.c)||!coverage.has(t.a)||!coverage.has(t.b)||!coverage.has(t.c))throw std::invalid_argument("invalid source");V c=t.centre();grouped[{int(std::floor(c.x/12)),int(std::floor(c.z/12))}].push_back(r);}
  if(ftruncate(fd,0))throw std::runtime_error("truncate packed file");
  auto leaf=[&](std::vector<Packed>& records,size_t a,size_t b){
   std::sort(records.begin()+a,records.begin()+b,[](const Packed&x,const Packed&y){return x.sourceIndex<y.sourceIndex;});ChunkEntry e;e.offset=d.extent_;e.count=uint32_t(b-a);for(size_t i=a;i<b;i++)e.bounds.add(packTri(records[i]).bounds());size_t bytes=(b-a)*sizeof(Packed);
   e.digest=sha(records.data()+a,bytes);exactWrite(fd,records.data()+a,bytes,e.offset);d.extent_+=bytes;d.entries_.push_back(e);
  };
  // Bound coarse-cell payloads: subdivide dense cells by stable median centroid.
  auto split=[&](auto&&self,std::vector<Packed>& records,size_t a,size_t b)->void{
   if(b-a<=4096){leaf(records,a,b);return;}
   Box centroids;for(size_t i=a;i<b;i++)centroids.add(packTri(records[i]).centre());auto span=centroids.b-centroids.a;int axis=span.x>span.y?(span.x>span.z?0:2):(span.y>span.z?1:2);
   size_t m=(a+b)/2;std::nth_element(records.begin()+a,records.begin()+m,records.begin()+b,[&](const Packed&x,const Packed&y){double u=packTri(x).centre()[axis],v=packTri(y).centre()[axis];return u==v?x.sourceIndex<y.sourceIndex:u<v;});self(self,records,a,m);self(self,records,m,b);
  };
  for(auto&g:grouped)split(split,g.second,0,g.second.size());
  d.root_=d.digestRoot();return d;
 }
 std::vector<unsigned char> manifest()const{return serialize();}
 static IndexedDirectory reopen(const std::vector<unsigned char>& b,const Digest&trustedRoot){
  if(b.size()<66||b.size()>1u<<20||sha(b.data(),b.size())!=trustedRoot||memcmp(b.data(),"LMSC03",6))throw std::runtime_error("manifest hash/format rejected");
  size_t at=6;auto get=[&](unsigned n){if(at+n>b.size())throw std::runtime_error("short manifest");uint64_t x=0;for(unsigned i=0;i<n;i++)x|=uint64_t(b[at++])<<(8*i);return x;};
  auto getD=[&](){uint64_t x=get(8);double y;memcpy(&y,&x,8);return y;};
  auto getV=[&](){return V{getD(),getD(),getD()};};
  IndexedDirectory d;d.known_={getV(),getV()};d.extent_=get(8);size_t n=get(4);
  if(!d.known_.valid()||n<1||n>4096||b.size()!=66+n*92||d.extent_!=90520ull*sizeof(Packed))throw std::runtime_error("manifest count/domain mismatch");
  d.entries_.reserve(n);uint64_t next=0,total=0;
  for(size_t i=0;i<n;i++){ChunkEntry e;e.bounds={getV(),getV()};e.offset=get(8);e.count=uint32_t(get(4));
   if(!e.bounds.valid()||!d.known_.has(e.bounds.a)||!d.known_.has(e.bounds.b)||e.offset!=next||!e.count||e.count>4096||at+32>b.size())throw std::runtime_error("invalid manifest descriptor");
   memcpy(e.digest.data(),b.data()+at,32);at+=32;next+=uint64_t(e.count)*sizeof(Packed);total+=e.count;d.entries_.push_back(e);
  }
  if(at!=b.size()||next!=d.extent_||total!=90520)throw std::runtime_error("manifest extent mismatch");
  d.root_=trustedRoot;if(d.digestRoot()!=trustedRoot)throw std::runtime_error("manifest canonical replay rejected");return d;
 }
 Digest root()const{return root_;}
 uint64_t extent()const{return extent_;}
 size_t indexBytes()const{return entries_.capacity()*sizeof(ChunkEntry);}
 const std::vector<ChunkEntry>&descriptors()const{return entries_;}
 ActiveIndexed load(int fd,Box envelope,uint64_t generation,const Digest&trustedRoot,size_t maxChunks,size_t maxTriangles)const{
  if(!generation||!envelope.valid()||!known_.has(envelope.a)||!known_.has(envelope.b))throw std::invalid_argument("scope outside trusted coverage");
  if(root_!=trustedRoot||digestRoot()!=trustedRoot)throw std::runtime_error("manifest digest rejected");
  struct stat s{};if(fstat(fd,&s)||s.st_size<0||uint64_t(s.st_size)!=extent_)throw std::runtime_error("packed extent mismatch");
  size_t count=0,faces=0;for(auto&e:entries_)if(e.bounds.overlaps(envelope)){++count;faces+=e.count;}
  if(!faces)throw std::invalid_argument("empty scope unsupported");
  if(count>maxChunks||faces>maxTriangles)throw std::length_error("budget rejected before reads");
  ActiveIndexed out;out.records.reserve(faces);
  for(auto&e:entries_)if(e.bounds.overlaps(envelope)){
   size_t n=e.count*sizeof(Packed),begin=out.records.size();out.records.resize(begin+e.count);
   exactRead(fd,out.records.data()+begin,n,e.offset);out.payloadRead+=n;out.chunksRead++;
   if(sha(out.records.data()+begin,n)!=e.digest)throw std::runtime_error("selected chunk digest mismatch");
   for(size_t i=begin;i<out.records.size();i++){auto&t=out.records[i];if(t.sourceIndex>=90520)throw std::runtime_error("source index invalid");auto v=packTri(t);if(!e.bounds.has(v.a)||!e.bounds.has(v.b)||!e.bounds.has(v.c))throw std::runtime_error("source bounds mismatch");}
  }
  // Restore original source order for deterministic raster ties/legacy tags.
  std::sort(out.records.begin(),out.records.end(),[](auto&a,auto&b){return a.sourceIndex<b.sourceIndex;});
  std::vector<Tri> tris;tris.reserve(out.records.size());for(auto&r:out.records)tris.push_back(packTri(r));
  auto mesh=std::make_shared<Mesh>(std::move(tris),known_,generation);
  if(mesh->tri.size()!=out.records.size())throw std::runtime_error("unexpected degenerate source");
  out.scope=Scope::make(std::move(mesh),envelope,maxChunks,maxTriangles);return out;
 }
};
}

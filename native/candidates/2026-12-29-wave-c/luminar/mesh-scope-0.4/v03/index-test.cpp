#include "indexed-scope.hpp"
#include "streamed-scope.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <sys/mman.h>
using namespace meshscope;
int main(int argc,char**argv){
 assert(argc==2);int fd=memfd_create("luminar-chunk-fixture",0);assert(fd>=0);
 auto raw=readScene(argv[1]);auto full=std::make_shared<Mesh>(convert(raw),domain(),1);auto dir=IndexedDirectory::cook(fd,raw,domain());auto root=dir.root();auto manifest=dir.manifest();dir=IndexedDirectory::reopen(manifest,root);assert(dir.manifest()==manifest);bool badManifest=false;auto broken=manifest;broken[67]^=1;try{IndexedDirectory::reopen(broken,root);}catch(const std::runtime_error&){badManifest=true;}assert(badManifest);raw.clear();raw.shrink_to_fit();
 std::ifstream ss(argv[1],std::ios::binary);StreamDirectory old(ss,domain());
 auto ref=Scope::make(full,domain(),100,100000);std::mt19937_64 rng(0xA995);
 auto r=[&](double x,double y){return x+(y-x)*double(rng()>>11)*0x1p-53;};size_t checks=0;uint64_t lo=UINT64_MAX,hi=0,total=0;
 for(int j=0;j<12;j++){double x=-37+6*j,z=-20+3*j;Box b{{x,-.5,z},{x+22,22,z+24}};auto s=dir.load(fd,b,2+j,root,100,100000);
  std::ifstream prior(argv[1],std::ios::binary);auto a=old.load(prior,b,2+j,100,100000);
  assert(s.scope.mesh->tri.size()<=a.mesh->tri.size());assert(s.payloadRead==s.records.size()*sizeof(Packed));
  for(auto&t:s.scope.mesh->tri){auto it=std::lower_bound(a.mesh->tri.begin(),a.mesh->tri.end(),t.id,[](auto&q,uint64_t id){return q.id<id;});assert(it!=a.mesh->tri.end()&&it->id==t.id);}
  for(int k=0;k<200;k++){V p{r(b.a.x,b.b.x),r(b.a.y,b.b.y),r(b.a.z,b.b.z)},q{r(b.a.x,b.b.x),r(b.a.y,b.b.y),r(b.a.z,b.b.z)};auto A=s.scope.trace(p,q),B=ref.trace(p,q);assert(A.code==B.code&&A.id==B.id&&std::abs(A.t-B.t)<1e-10);++checks;}
  assert(s.scope.trace(b.a,{b.b.x+.1,b.b.y,b.b.z}).code==Code::OutsideScope);
  lo=std::min(lo,s.payloadRead);hi=std::max(hi,s.payloadRead);total+=s.payloadRead;
  printf("window=%d active=%zu coarse_active=%zu chunks=%zu authenticated_read_bytes=%llu active_mesh_and_records_plus_index=%zu\n",j,s.records.size(),a.mesh->tri.size(),s.chunksRead,(unsigned long long)s.payloadRead,s.scope.mesh->bytes()+s.records.capacity()*sizeof(Packed)+dir.indexBytes());
 }
 Box b{{-37,-.5,-20},{-15,22,4}};auto before=dir.load(fd,b,99,root,100,100000);
 Digest bad=root;bad[0]^=1;bool rootRejected=false,budget=false,selected=false,extent=false;
 try{dir.load(fd,b,100,bad,100,100000);}catch(const std::runtime_error&){rootRejected=true;}
 try{dir.load(fd,domain(),100,root,1,10);}catch(const std::length_error&){budget=true;}
 auto d=dir.descriptors();for(auto&e:d)assert(e.count<=4096);auto sel=*std::find_if(d.begin(),d.end(),[&](auto&e){return e.bounds.overlaps(b);});auto unsel=*std::find_if(d.begin(),d.end(),[&](auto&e){return !e.bounds.overlaps(b);});
 unsigned char v;exactRead(fd,&v,1,unsel.offset+16);unsigned char z=v^1;exactWrite(fd,&z,1,unsel.offset+16);
 auto unaffected=dir.load(fd,b,101,root,100,100000);assert(unaffected.records.size()==before.records.size());assert(memcmp(unaffected.records.data(),before.records.data(),before.records.size()*sizeof(Packed))==0);
 try{dir.load(fd,domain(),102,root,100,100000);}catch(const std::runtime_error&){selected=true;}assert(selected);
 exactWrite(fd,&v,1,unsel.offset+16);selected=false;exactRead(fd,&v,1,sel.offset+16);z=v^1;exactWrite(fd,&z,1,sel.offset+16);
 try{dir.load(fd,b,103,root,100,100000);}catch(const std::runtime_error&){selected=true;}assert(selected);
 exactWrite(fd,&v,1,sel.offset+16);assert(ftruncate(fd,dir.extent()-1)==0);try{dir.load(fd,b,104,root,100,100000);}catch(const std::runtime_error&){extent=true;}
 assert(rootRejected&&budget&&extent&&selected);assert(before.scope.mesh->tri.size()==unaffected.scope.mesh->tri.size());
 printf("reference_queries=%zu directory_chunks=%zu directory_bytes=%zu packed_extent=%llu selected_bytes=%llu..%llu total_selected_bytes=%llu prior_sequential_bytes=%llu root/budget/truncated/selected_corrupt_rejected=yes unselected_corrupt_detected_on_admission=yes\n",checks,d.size(),dir.indexBytes(),(unsigned long long)dir.extent(),(unsigned long long)lo,(unsigned long long)hi,(unsigned long long)total,(unsigned long long)(90520ull*64*12));
 printf("manifest_bytes=%zu root=",manifest.size());for(auto b:root)printf("%02x",unsigned(b));printf(" reopen_without_source_scan=yes tampered_manifest_rejected=yes\n");close(fd);
}

#include "streamed-scope.hpp"
#include <cassert>
#include <cstdio>
#include <random>
#include <sstream>
using namespace meshscope;
int main(int argc,char**argv){
 assert(argc==2);std::ifstream a(argv[1],std::ios::binary);StreamDirectory d(a,domain());auto full=std::make_shared<Mesh>(convert(readScene(argv[1])),domain(),1);auto reference=Scope::make(full,domain(),100,100000);
 size_t min=100000000,max=0,checks=0,mintris=1000000,maxtris=0;
 std::mt19937_64 rng(0xA995);auto r=[&](double x,double y){return x+(y-x)*double(rng()>>11)*0x1p-53;};
 for(int j=0;j<12;j++){double x=-37+6*j,z=-20+3*j;Box b{{x,-.5,z},{x+22,22,z+24}};std::ifstream source(argv[1],std::ios::binary);auto s=d.load(source,b,2+j,100,100000);
  size_t resident=s.mesh->bytes()+d.indexBytes();min=std::min(min,resident);max=std::max(max,resident);mintris=std::min(mintris,s.mesh->tri.size());maxtris=std::max(maxtris,s.mesh->tri.size());
  for(int k=0;k<200;k++){V p{r(b.a.x,b.b.x),r(b.a.y,b.b.y),r(b.a.z,b.b.z)},q{r(b.a.x,b.b.x),r(b.a.y,b.b.y),r(b.a.z,b.b.z)};auto A=s.trace(p,q),B=reference.trace(p,q);assert(A.code==B.code&&A.id==B.id&&std::abs(A.t-B.t)<1e-10);++checks;}
  assert(s.trace(b.a,{b.b.x+.1,b.b.y,b.b.z}).code==Code::OutsideScope);
  printf("window=%d active_source_faces=%zu active_chunks=%zu optical_resident_estimate=%zu\n",j,s.mesh->tri.size(),s.chunks.size(),resident);
 }
 bool budget=false,stale=false;try{std::ifstream source(argv[1],std::ios::binary);d.load(source,domain(),99,1,10);}catch(const std::length_error&){budget=true;}
 std::ifstream f(argv[1],std::ios::binary);std::string mod((std::istreambuf_iterator<char>(f)),{});mod[mod.size()-1]^=1;std::istringstream changed(mod);try{d.load(changed,{{-37,-.5,-20},{-15,22,4}},99,100,100000);}catch(const std::runtime_error&){stale=true;}
 assert(budget&&stale);
 printf("stream_reference_checks=%zu directory_chunks=%zu directory_bytes=%zu full_mesh_selected_alloc=%zu active_plus_directory_alloc=%zu..%zu active_faces=%zu..%zu stale_record_rejected=yes preallocation_budget_rejected=yes\n",checks,d.chunks(),d.indexBytes(),full->bytes(),min,max,mintris,maxtris);
}

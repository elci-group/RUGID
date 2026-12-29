#include <array>
#include <vector>
#include <string>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cassert>
#include <algorithm>
#include <limits>
#include <iostream>
using std::max;
inline float clamp(float v){return std::min(1.f,std::max(0.f,v));}
struct V{float x{},y{},z{};float dot(V b)const{return x*b.x+y*b.y+z*b.z;}};
struct TexMatTerms{V incident{},halfway{};float direct=0;};
#include <human-bank.hpp>
#include <texmat.hpp>
#include "human-texmat.hpp"
int main(){
 const auto&bank=texmat::Bank::shared();human_texmat::Registry r;assert(r.build(bank));unsigned roles=0,slots=0;for(auto b:r.data)if(b.role!=human_texmat::Unknown)slots++;assert(slots==133);
 uint64_t checks=0,h=1469598103934665603ull;for(unsigned role=0;role<human_texmat::Count;role++){
  const auto s=human_texmat::stack(human_texmat::Role(role));for(auto l:{s.top,s.carrier})for(int k=0;k<256;k++){
   human_texmat::Sample a,b;float u=float((k*37)%251)/251.f,v=float((k*59)%253)/253.f;const float foot=1.f+float(k%65);
   assert(human_texmat::sample(bank,l.page,u,v,foot,a));assert(human_texmat::sample(bank,l.page,u,v,foot,b));assert(!std::memcmp(&a,&b,sizeof(a)));
   const auto f=human_texmat::response(a,{{.45f,.26f,.85f},{.47f,.20f,.86f},.78f});assert(std::isfinite(f)&&f>=.65f&&f<=1.16f);
   h=(h^a.nx^uint64_t(a.ny)<<8^uint64_t(a.rough)<<16^uint64_t(a.ao)<<24)*1099511628211ull;checks+=5;
  }roles++;
 }
 human_texmat::Sample s{};assert(!human_texmat::sample(bank,human_texmat::Fabric,std::numeric_limits<float>::quiet_NaN(),0,1,s));assert(!human_texmat::sample(bank,human_texmat::Fibre,0,0,std::numeric_limits<float>::infinity(),s));assert(!human_texmat::sample(bank,human_texmat::Smooth,1e6f,0,1,s));std::cout<<"roles="<<roles<<" slots="<<slots<<" deterministic_sample_response_checks="<<checks<<" rejects=3 hash="<<h<<"\n";
}

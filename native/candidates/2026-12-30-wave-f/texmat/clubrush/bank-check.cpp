#include "texmat.hpp"
#include "clubrush.hpp"
#include <cassert>
#include <fstream>
#include <iterator>
int main(int argc,char**argv){
 assert(argc==5);texmat::Bank reference;assert(reference.load(argv[1]));
 clubrush::Bank privateBank;assert(privateBank.load(argv[2]));
 size_t count=0;for(unsigned r=71;r<=77;r++)for(unsigned m=0;m<=6;m++){
  auto*a=reference.tile(r,m);auto*b=privateBank.tile(r,m);assert(a&&b);
  unsigned n=64u>>m;assert(!memcmp(a,b,n*n*4));count+=n*n*4;
 }
 assert(privateBank.tile(70,0)==nullptr&&!privateBank.tile(78,0)&&!privateBank.tile(71,7));
 printf("Independent native prior full Bank exact across 49 role/mip pages, %zu channel bytes; private resident %zu bytes; out-of-role 3 rejected\n",count,privateBank.resident());
 assert(!privateBank.load("/no-clubrush-private-bank-available"));assert(!privateBank.ready&&!privateBank.resident()&&!privateBank.tile(71,0));assert(privateBank.load(argv[2]));
 std::ifstream f(argv[3],std::ios::binary);std::vector<uint8_t>raw{std::istreambuf_iterator<char>(f),std::istreambuf_iterator<char>()};
 clubrush::Binding bound;assert(bound.load(argv[4],raw)&&bound.get(39951)&&!bound.get(39952));
 assert(!bound.load("/no-clubrush-role-sidecar-available",raw)&&!bound.get(0)&&bound.records.empty());
 assert(bound.load(argv[4],raw)&&bound.get(0));raw[0]^=1;assert(!bound.load(argv[4],raw)&&!bound.get(0)&&bound.records.empty());
 puts("Private bank valid->missing->valid and bound sidecar valid->missing->valid->corrupt-source revoke exact: no stale activation.");

}

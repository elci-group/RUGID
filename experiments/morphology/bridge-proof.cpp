#include "txmp-bridge.hpp"
#include <algorithm>
#include <cassert>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <vector>
#include <zlib.h>
int main(int argc,char** argv){
 assert(argc==3);
 auto read=[](const char* f){std::ifstream data(f,std::ios::binary);assert(data.good());return std::vector<uint8_t>(std::istreambuf_iterator<char>(data),{});};
 const auto optical=read(argv[1]), profile=read(argv[2]);
 const auto crc=uint32_t(crc32(0,optical.data(),uInt(optical.size())));
 texmat::MorphologyState glass;
 assert(!glass.bind(profile.data(),profile.size(),2,crc));
 assert(!glass.bind(profile.data(),profile.size(),1,crc^1));
 assert(glass.bind(profile.data(),profile.size(),1,crc)&&glass.sparse()==0);
 auto update=glass.impact(440,360,6'400'000);
 assert(update.ok&&update.revision==1&&update.edges==128&&update.spent_uJ<=6'400'000);
 std::vector<uint16_t> ids(glass.sparse()); assert(glass.sparse(ids.data(),ids.size())==ids.size());
 assert(std::adjacent_find(ids.begin(),ids.end(),std::greater_equal<uint16_t>())==ids.end());
 assert(!glass.impact(99999,0,1).ok&&ids.size()==glass.sparse()); // wrong coordinates don't mutate state
 assert(optical==read(argv[1]) && profile==read(argv[2]));
 printf("TXMP native C++ bridge, original optical bank and cooked sidecar byte-identical; parent page=1; %u cracks, payload=%zu bytes, spent=%llu uJ\n",
  update.edges,ids.size()*sizeof(uint16_t),(unsigned long long)update.spent_uJ);
}

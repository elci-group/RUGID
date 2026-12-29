#include "astral-region-erfa.hpp"
#include "astral-native.hpp"
#include <iostream>
#include <set>
#include <stdexcept>
#include <map>
int main(int argc,char**argv){
 if(argc!=3)return 64;
 astral_native::Catalogue cat;astral_catalogue::Constellations c;
 if(!cat.load(argv[1])||!c.load(argv[2]))return 65;
 astral_erfa::MeanB1875 f;size_t n=0,edge=0;std::set<std::string> names;
 std::map<uint32_t,std::string> example={{11767,"UMi"},{32349,"CMa"},{27989,"Ori"},{24436,"Ori"},{91262,"Lyr"},{69673,"Boo"},{24608,"Aur"},{37279,"CMi"},{80763,"Sco"},{97649,"Aql"},{102098,"Cyg"},{113368,"PsA"}};
 for(auto&s:cat.stars){
  auto p=f.classify(c,s.ra,s.dec);if(p.code.empty())throw std::runtime_error("empty region");
  names.insert(p.code);n++;if(!p.stableAtOneArcmin)edge++;
  auto it=example.find(s.id);if(it!=example.end()){
   if(it->second!=p.code)throw std::runtime_error("known membership mismatch");example.erase(it);
  }
 }
 if(names.size()!=88||example.size()!=0)throw std::runtime_error("incomplete");
 std::cout<<"catalogue_regions_assigned="<<n<<" distinct_IAU_names="<<names.size()<<" known_examples=12 uncertain_at_1arcmin="<<edge<<" (mean B1875, not an exact FK4 boundary realization)\n";
}

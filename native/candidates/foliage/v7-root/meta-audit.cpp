#include "canonical-build.hpp"
#include "build-site.hpp"
#include <cassert>
int main(){auto g=buildSite();auto&s=g.leaf;uint64_t h=1469598103934665603ull;size_t checks=0;for(size_t i=0;i<s.n();i++){h=leaves::F(h,s.id[i]);h=leaves::F(h,s.phase[i]);h=leaves::F(h,s.flags[i]);h=leaves::F(h,s.yaw[i]);h=leaves::F(h,s.pitch[i]);h=leaves::F(h,s.season[i]);h=leaves::F(h,s.size[i]);}
#ifdef V7
 for(auto&t:g.canonical)for(auto&b:C::branches(t))if(b.active)for(uint16_t k=1;k<=b.leaf_slots;k++){auto l=C::leaf(t,b,k);if(!l.living)continue;auto it=std::lower_bound(s.id.begin(),s.id.end(),l.id);assert(it!=s.id.end()&&*it==l.id);size_t i=it-s.id.begin();assert(s.x[i]==l.position_um.x&&s.y[i]==l.position_um.y&&s.z[i]==l.position_um.z);checks++;}
 assert(checks==s.n());
#endif
 std::cout<<"meta "<<h<<" tree "<<canonical_checksum(g)<<" leaves "<<s.n()<<" carrier "<<s.checksum()<<" exact_um_coordinate_checks "<<checks<<std::endl;}

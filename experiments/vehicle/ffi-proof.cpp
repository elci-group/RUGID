#include "contact-stack-ffi.hpp"
#include <cmath>
#include <cassert>
#include <cstdio>
using namespace rugid::texmat;
int main(){
 std::array<Law,3> laws={{{7850,.83,125,2400,48,244},{1300,3.2,260,6300,75,128},{7200,10.4,6500,51200,3400,0}}};
 std::array<Element,3> car={{{1,0,{-735,650,2050},{-150,737,2120},1,0},
 {2,1,{-748,622,1940},{-90,756,1990},1,0},{3,2,{-722,590,1810},{-120,770,1850},1,0}}};
 std::array<Patch,3> patch{};
 const auto r=rugid_texmat_contact_stack_v1(car.data(),car.size(),laws.data(),laws.size(),{1,2,-1,0,240.,1450.},patch.data(),patch.size());
 assert(r.valid==1&&r.stop==3&&r.count==3&&r.travel==150.);
 assert(std::abs(patch[0].transmitted-patch[1].reaction)<1.e-8);
 assert(!rugid_texmat_stop_impulse_v1(r,160.,.06,0).valid);
 const auto gate=rugid_texmat_stop_impulse_v1(r,160.,.06,1);
 assert(gate.valid&&gate.supportNs+gate.impacterNs==0.&&std::abs(r.remaining-gate.reboundJ-gate.dissipatedJ)<1.e-8);
 printf("native Rust/C++ contact bridge: stop=%u displacement=%.3f transfer_N=%.3f residual_energy_J=%.3f balanced_stop_impulse_Ns=%.3f\n",r.stop,r.travel,patch[0].transmitted,r.remaining,gate.supportNs);
}

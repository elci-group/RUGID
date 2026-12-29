#include "layered-vehicle-texmat.hpp"
#include <cstdio>
using namespace vehicle_texmat;
int main(){printf("native_profile,ordered_index,native_material_id,ior,thickness_m,sigma_r_m,sigma_g_m,sigma_b_m\n");for(int p=0;p<10;p++){auto q=stack(Profile(p));for(unsigned j=0;j<q.n;j++){auto m=q.plies[j];printf("%u,%u,%u,%.8f,%.8f,%.8f,%.8f,%.8f\n",p,j,unsigned(m.id),m.ior,m.thicknessM,m.extinction[0],m.extinction[1],m.extinction[2]);}}}

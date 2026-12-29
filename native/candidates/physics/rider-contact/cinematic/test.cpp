#include <initializer_list>
#include "rolling-phase.hpp"
#include <cstdio>
#include <cassert>
#include <cmath>
int main(){
 unsigned count=0; float worst=0,originalWorst=0;
 for(float R:{.28f,.344f,.353f,.40f}) for(float travel:{-.5f,-.1f,0.f,.1f,.5f,10.f,70.f}){
   float phase=film_wheel_phase(travel,R);
   assert(std::abs(phase*R-travel)<1e-5f);
   for(int i=0;i<64;i++){
     float p=i*.09817477f;
     float y=R*std::cos(p),z=R*std::sin(p),u,v;
     film_wheel_rotate_yz(y,z,0,0,phase,u,v);
     assert(std::abs(std::hypot(u,v)-R)<1e-6f);
     count++;
   }
   // Instantaneous contact at bottom (local relative wheel), signed rolling.
   for(float ds:{-.0001f,.0001f}){
     float y,z;film_wheel_rotate_yz(-R,0,0,0,film_wheel_phase(ds,R),y,z);
     float residual=std::abs(ds+z);
     worst=std::max(worst,residual);
     film_wheel_rotate_yz(-R,0,0,0,-film_wheel_phase(ds,R),y,z);
     originalWorst=std::max(originalWorst,std::abs(ds+z));
     assert(residual<1e-7f);count++;
   }
 }
 printf("actual corrected film transform %u checks, contact displacement residual %.9g m, legacy %.9g m for 0.1mm rolling step\n",count,worst,originalWorst);
 assert(originalWorst>1.99e-4f);
}
